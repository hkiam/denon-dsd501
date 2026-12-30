#!/usr/bin/env python3
"""A phone for btd (module/bt), without a radio: Bumble's simulated controllers on a simulated air.

    python3 -m venv VENV && VENV/bin/pip install bumble==0.0.236
    make -f module/bt/Makefile BTSTACK=... OUT=OUT
    VENV/bin/python denon/tools/bt_sim.py OUT/btd TONE.sbc [--firmware DIR]

TONE.sbc: 1 kHz, 44.1 kHz stereo (ffmpeg -f lavfi -i sine=frequency=1000:sample_rate=44100:duration=20,volume=0.5 -ac 2
-c:a sbc -b:a 328k TONE.sbc).

btd gets the other end of a socket that behaves like a USB adapter: with --firmware one with Realtek's RTL8761BU, which
wants its firmware first (and here compares what arrives with its own reading of the file). Then phones find the
speaker, pair, play, show titles, turn the volume from both sides, press and hear keys, leave, come back, get called,
and are refused. What it cannot show: a real chip, a real radio, real phones' moods.
"""

import argparse
import array
import asyncio
import math
import os
import struct
import sys
import tempfile

from bumble import avc, avctp, avrcp, hci, l2cap
from bumble.a2dp import (
    A2DP_SBC_CODEC_TYPE,
    SbcMediaCodecInformation,
    SbcPacketSource,
    make_audio_source_service_sdp_records,
)
from bumble.avdtp import (
    AVDTP_AUDIO_MEDIA_TYPE,
    MediaCodecCapabilities,
    MediaPacketPump,
    find_avdtp_service_with_connection,
)
from bumble.avdtp import (
    Protocol as Avdtp,
)
from bumble.controller import Controller
from bumble.core import AdvertisingData, PhysicalTransport
from bumble.device import Device, DeviceConfiguration
from bumble.keys import MemoryKeyStore
from bumble.link import LocalLink
from bumble.pairing import PairingConfig
from bumble.transport.common import PacketParser

SPEAKER = "02:00:00:00:00:13"
Sbc = SbcMediaCodecInformation


class Radio(Controller):
    """Bumble's controller, taught what the classic side of one needs beyond what it does by itself."""

    lmp_features = hci.LmpFeatureMask(int.from_bytes(bytes.fromhex("ffff8ffedbff5b870100000000000000"), "little"))
    lmp_features_max_page_number = 1
    acl_data_packet_length = 1021
    total_num_acl_data_packets = 6
    supported_commands = set(hci.HCI_SUPPORTED_COMMANDS_MASKS)
    class_of_device = 0
    eir = b""

    # -- the answers to what it doesn't know

    def on_hci_command(self, command):
        if isinstance(command, hci.HCI_SyncCommand):
            return hci.HCI_StatusReturnParameters(0)
        self._send_hci_command_status(hci.HCI_ErrorCode.UNKNOWN_HCI_COMMAND_ERROR, command.op_code)
        return None

    def on_hci_write_class_of_device_command(self, command):
        self.class_of_device = command.class_of_device
        return hci.HCI_StatusReturnParameters(0)

    def on_hci_write_extended_inquiry_response_command(self, command):
        self.eir = command.extended_inquiry_response
        return hci.HCI_StatusReturnParameters(0)

    def on_hci_read_encryption_key_size_command(self, command):
        return hci.HCI_Read_Encryption_Key_Size_ReturnParameters(0, command.connection_handle, 16)

    # -- being found, being called

    def on_hci_inquiry_command(self, command):
        self._send_hci_command_status(0, command.op_code)
        for other in self.link.controllers:
            if other is not self and other.classic_scan_enable & 1:
                self.send_hci_packet(
                    hci.HCI_Extended_Inquiry_Result_Event(
                        1, other.public_address, 0, 0, other.class_of_device, 0, -40, other.eir.ljust(240, b"\0")
                    )
                )
        asyncio.get_running_loop().call_later(0.5, self.send_hci_packet, hci.HCI_Inquiry_Complete_Event(0))

    def on_hci_inquiry_cancel_command(self, _command):
        return hci.HCI_StatusReturnParameters(0)

    def on_hci_create_connection_command(self, command):
        other = self.link.find_classic_controller(command.bd_addr)
        if other is None or not other.classic_scan_enable & 2:
            self._send_hci_command_status(0, command.op_code)
            self.on_classic_connection_complete(command.bd_addr, hci.HCI_ErrorCode.PAGE_TIMEOUT_ERROR)
            return None
        return super().on_hci_create_connection_command(command)

    def on_link_acl_data(self, sender_address, transport, data):
        connection = self.classic_connections.get(sender_address)
        if connection is None:
            return
        size = self.acl_data_packet_length
        for at in range(0, len(data), size):
            part = data[at : at + size]
            self.send_hci_packet(hci.HCI_AclDataPacket(connection.handle, 1 if at else 2, 0, len(part), part))

    # -- who is who: the caller's host is asked for its key first, then the other's

    def far(self, connection):
        other = self.link.find_classic_controller(connection.peer_address)
        return other, other.classic_connections[self.public_address]

    def authenticated(self, connection, status):
        super().send_hci_packet(hci.HCI_Authentication_Complete_Event(status, connection.handle))

    def on_hci_authentication_requested_command(self, command):
        connection = self.find_classic_connection_by_handle(command.connection_handle)
        self._send_hci_command_status(hci.HCI_COMMAND_STATUS_PENDING, command.op_code)
        connection.ssp_state = type(connection.ssp_state)(is_initiator=True)
        self.send_hci_packet(hci.HCI_Link_Key_Request_Event(connection.peer_address))

    def on_hci_link_key_request_reply_command(self, command):
        connection = self.classic_connections[command.bd_addr]
        other, there = self.far(connection)
        connection.ssp_state.link_key = command.link_key
        if connection.ssp_state.is_initiator:
            there.ssp_state = type(there.ssp_state)()
            other.send_hci_packet(hci.HCI_Link_Key_Request_Event(self.public_address))
        else:
            same = there.ssp_state.link_key == command.link_key
            other.authenticated(there, 0 if same else hci.HCI_ErrorCode.AUTHENTICATION_FAILURE_ERROR)
        return hci.HCI_StatusAndAddressReturnParameters(0, command.bd_addr)

    def on_hci_link_key_request_negative_reply_command(self, command):
        connection = self.classic_connections[command.bd_addr]
        other, there = self.far(connection)
        if connection.ssp_state.is_initiator:
            there.ssp_state = type(there.ssp_state)()
            self.send_hci_packet(hci.HCI_IO_Capability_Request_Event(connection.peer_address))
        else:
            other.authenticated(there, hci.HCI_ErrorCode.PIN_OR_KEY_MISSING_ERROR)
        return hci.HCI_StatusAndAddressReturnParameters(0, command.bd_addr)

    def send_hci_packet(self, packet):
        if isinstance(packet, hci.HCI_Authentication_Complete_Event):
            connection = self.find_classic_connection_by_handle(packet.connection_handle)
            if connection and not connection.ssp_state.is_initiator:
                return  # only who asked hears of it
        if isinstance(packet, hci.HCI_Link_Key_Notification_Event):
            packet = hci.HCI_Link_Key_Notification_Event(packet.bd_addr, packet.link_key, 4)  # nobody looked at a code
        super().send_hci_packet(packet)

    def on_hci_set_connection_encryption_command(self, command):
        connection = self.find_classic_connection_by_handle(command.connection_handle)
        other, there = self.far(connection)
        self._send_hci_command_status(hci.HCI_COMMAND_STATUS_PENDING, command.op_code)
        ok = connection.ssp_state.link_key is not None and connection.ssp_state.link_key == there.ssp_state.link_key
        self.send_hci_packet(hci.HCI_Encryption_Change_Event(0 if ok else 6, connection.handle, int(ok)))
        if ok:
            other.send_hci_packet(hci.HCI_Encryption_Change_Event(0, there.handle, 1))


class Realtek:
    """The chip before its firmware runs: a few vendor commands, and the pieces, which it puts together."""

    def __init__(self, folder):
        self.got, self.done, self.running = b"", False, False
        d = open(os.path.join(folder, "rtl8761bu_fw"), "rb").read()
        config = open(os.path.join(folder, "rtl8761bu_config"), "rb").read()
        version, n = struct.unpack_from("<IH", d, 8)
        chips = struct.unpack_from(f"<{n}H", d, 14)
        lengths = struct.unpack_from(f"<{n}H", d, 14 + 2 * n)
        offsets = struct.unpack_from(f"<{n}I", d, 14 + 4 * n)
        i = chips.index(self.ROM + 1)
        # the patch for this chip, its last four bytes replaced by the version, then the configuration
        self.want = d[offsets[i] : offsets[i] + lengths[i] - 4] + struct.pack("<I", version) + config

    ROM = 1

    def answer(self, op, p):
        """The answer's parameters, or None for a command it leaves to the controller"""
        if op == 0xFC61:  # read a register: the LMP subversion, or the key's number
            return b"\0" + (struct.pack("<H", 0x8761) if p[1] == 0x38 else b"\0\0") + b"\0\0"
        if op == 0xFC6D:
            return bytes([0, self.ROM])
        if op == 0xFC20:
            self.got += p[1:]
            self.done = bool(p[0] & 0x80)
            return bytes([0, p[0]])
        if op == 0x0C03 and self.done:
            self.running = True
        return None


class Adapter:
    """H4 on a socket, between btd and its controller"""

    def __init__(self, path, radio, chip):
        self.path, self.radio, self.chip = path, radio, chip
        self.commands = []

    async def listen(self):
        if isinstance(self.path, int):
            self.server = await asyncio.start_server(self.connected, "0.0.0.0", self.path)
        else:
            self.server = await asyncio.start_unix_server(self.connected, self.path)

    async def connected(self, reader, writer):
        parser = PacketParser(self)
        self.writer = writer
        self.radio.host = self.Host(writer)
        while data := await reader.read(4096):
            parser.feed_data(data)
        writer.close()

    class Host:
        def __init__(self, writer):
            self.writer = writer

        def on_packet(self, packet):
            self.writer.write(packet)

    def on_packet(self, packet):  # from btd
        if packet[0] == 1:
            op = struct.unpack_from("<H", packet, 1)[0]
            self.commands.append(op)
            answer = self.chip.answer(op, packet[4:]) if self.chip else None
            if answer is not None:
                self.writer.write(bytes([4, 0x0E, 3 + len(answer), 1]) + struct.pack("<H", op) + answer)
                return
        self.radio.on_packet(packet)


class Btd:
    def __init__(self, binary, arguments):
        self.command = [binary, *arguments]
        self.lines, self.pcm, self.blocks = [], b"", []
        self.news = asyncio.Event()

    async def start(self):
        self.process = await asyncio.create_subprocess_exec(
            *self.command, stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE
        )
        self.reader = asyncio.create_task(self.read())

    async def read(self):
        out = self.process.stdout
        try:
            while True:
                kind, size = struct.unpack("<cH", await out.readexactly(3))
                data = await out.readexactly(size)
                if kind == b"P":
                    self.pcm += data
                    self.blocks.append(size)
                else:
                    self.lines.append(data.decode())
                    print("    btd:", self.lines[-1])
                self.news.set()
        except asyncio.IncompleteReadError:
            self.lines.append("(end)")
            self.news.set()

    def send(self, line):
        self.process.stdin.write(line.encode() + b"\n")

    async def line(self, start, timeout=6):
        """The next line that starts so, and all before it are done with"""

        async def find():
            while True:
                for i, line in enumerate(self.lines):
                    if line.startswith(start):
                        del self.lines[: i + 1]
                        return line
                self.news.clear()
                await self.news.wait()

        try:
            return await asyncio.wait_for(find(), timeout)
        except TimeoutError:
            raise AssertionError(f"btd never said {start!r}, only {self.lines}") from None

    async def quit(self):
        self.send("quit")
        return await asyncio.wait_for(self.process.wait(), 5)


class Player(avrcp.Delegate):
    """The phone's player: what the speaker presses, and the volume it shows"""

    def __init__(self):
        events = [avrcp.EventId.PLAYBACK_STATUS_CHANGED, avrcp.EventId.TRACK_CHANGED]
        super().__init__(events)
        self.keys = asyncio.Queue()
        self.playback_status = avrcp.PlayStatus.PAUSED

    async def on_key_event(self, key, pressed, data):
        if pressed:
            self.keys.put_nowait(key)


class Remote(avrcp.Protocol):
    title, artist = "Für Elise", "Ludwig van Beethoven"

    def _on_command_pdu(self, pdu_id, pdu):
        if pdu_id != avrcp.PduId.GET_ELEMENT_ATTRIBUTES:
            return super()._on_command_pdu(pdu_id, pdu)
        label = self.receive_command_state.transaction_label
        self.receive_command_state = None
        ids = avrcp.MediaAttributeId
        values = [(ids.TITLE, self.title), (ids.ARTIST_NAME, self.artist)]
        self.send_avrcp_response(
            label,
            avc.ResponseFrame.ResponseCode.IMPLEMENTED_OR_STABLE,
            avrcp.GetElementAttributesResponse(
                [avrcp.MediaAttribute(i, avrcp.CharacterSetId.UTF_8, v) for i, v in values]
            ),
        )


class Phone:
    def __init__(self, link, name, address):
        self.name = name
        self.radio = Radio(name, link=link, public_address=address)
        config = DeviceConfiguration(
            name=name,
            class_of_device=0x5A020C,
            classic_enabled=True,
            le_enabled=False,
            classic_sc_enabled=False,
            classic_smp_enabled=False,
        )
        self.device = Device.from_config_with_hci(config, self.radio, self.radio)
        self.radio.host = self.device.host
        self.device.keystore = MemoryKeyStore()
        self.device.sdp_service_records = {0x10001: make_audio_source_service_sdp_records(0x10001)}
        self.device.pairing_config_factory = lambda connection: PairingConfig(mitm=False)
        self.connection = None
        self.called = asyncio.Event()
        self.device.on("connection", self.on_connection)
        self.new_remote()
        self.device.create_l2cap_server(
            l2cap.ClassicChannelSpec(avctp.AVCTP_PSM), lambda channel: self.remote._on_avctp_connection(channel)
        )

    def new_remote(self):
        self.player = Player()
        self.remote = Remote(self.player)

    def on_connection(self, connection):
        self.connection = connection
        self.called.set()

    async def find(self):
        found = {}

        def result(address, class_of_device, data, rssi):
            name = data.get(AdvertisingData.COMPLETE_LOCAL_NAME) or data.get(AdvertisingData.SHORTENED_LOCAL_NAME)
            found[str(address).split("/")[0]] = (class_of_device, name)

        self.device.on("inquiry_result", result)
        await self.device.start_discovery(auto_restart=False)
        await asyncio.sleep(0.7)
        self.device.remove_listener("inquiry_result", result)
        return found

    async def connect(self):
        self.connection = await self.device.connect(SPEAKER, transport=PhysicalTransport.BR_EDR)
        await self.connection.authenticate()
        await self.connection.encrypt()

    async def control(self):
        await self.remote.connect(self.connection)

    async def play(self, tone, seconds):
        version = await find_avdtp_service_with_connection(self.connection)
        assert version, "no A2DP sink in the speaker's SDP records"
        protocol = await Avdtp.connect(self.connection, version)
        await protocol.discover_remote_endpoints()
        sink = protocol.find_remote_sink_by_codec(AVDTP_AUDIO_MEDIA_TYPE, A2DP_SBC_CODEC_TYPE)
        assert sink, "no SBC sink"
        file = open(tone, "rb")

        async def read(n):
            data = file.read(n)
            if not data:  # for ever
                file.seek(0)
                data = file.read(n)
            return data

        pump = MediaPacketPump(SbcPacketSource(read, 800).packets)
        codec = MediaCodecCapabilities(
            AVDTP_AUDIO_MEDIA_TYPE,
            A2DP_SBC_CODEC_TYPE,
            Sbc(
                Sbc.SamplingFrequency.SF_44100,
                Sbc.ChannelMode.STEREO,
                Sbc.BlockLength.BL_16,
                Sbc.Subbands.S_8,
                Sbc.AllocationMethod.LOUDNESS,
                2,
                53,
            ),
        )
        source = protocol.add_source(codec, pump, delay_reporting=True)
        self.delay = None
        source.on("delay_report", lambda delay: setattr(self, "delay", delay))
        stream = await protocol.create_stream(source, sink)
        await stream.start()
        await asyncio.sleep(seconds)
        await stream.stop()
        return stream


checks = 0


def check(what, right, seen=""):
    global checks
    print(("ok    " if right else "WRONG ") + what + (f": {seen}" if seen != "" else ""))
    if not right:
        sys.exit(1)
    checks += 1


def measure(pcm):
    """Frequency by zero crossings and peak of both channels"""
    s = array.array("h", pcm)
    result = []
    for channel in range(2):
        x = s[channel::2][2000:]
        ups = [i for i in range(1, len(x)) if x[i - 1] < 0 <= x[i]]
        rms = math.sqrt(sum(v * v for v in x) / len(x))
        result.append((44100 * (len(ups) - 1) / (ups[-1] - ups[0]), rms))
    return result


async def serve(a):
    """The speaker itself (`denon-bt --hci tcp:THIS:PORT`): a phone pairs, plays, pauses, and plays again."""
    link = LocalLink()
    radio = Radio("speaker", link=link, public_address=SPEAKER)
    adapter = Adapter(a.serve, radio, None)
    adapter.writer = None
    await adapter.listen()
    print("waiting for the speaker", flush=True)
    while not adapter.writer:
        await asyncio.sleep(0.1)
    phone = Phone(link, "Phone A", "02:00:00:00:00:01")
    await phone.device.power_on()
    await asyncio.sleep(4)
    print("found:", await phone.find(), flush=True)
    await phone.connect()
    await phone.control()
    print("connected", flush=True)
    stream = None
    for seconds in (a.seconds, 5):
        phone.player.playback_status = avrcp.PlayStatus.PLAYING
        phone.remote.notify_playback_status_changed(avrcp.PlayStatus.PLAYING)
        print("plays", seconds, "s", flush=True)
        if stream:
            await stream.start()
            await asyncio.sleep(seconds)
            await stream.stop()
        else:
            stream = await phone.play(a.tone, seconds)
        phone.player.playback_status = avrcp.PlayStatus.PAUSED
        phone.remote.notify_playback_status_changed(avrcp.PlayStatus.PAUSED)
        print("paused", flush=True)
        await asyncio.sleep(6)
    keys = []
    while not phone.player.keys.empty():
        keys.append(phone.player.keys.get_nowait())
    print("keys from the speaker:", keys)


async def main():
    p = argparse.ArgumentParser()
    p.add_argument("btd")
    p.add_argument("tone")
    p.add_argument("--firmware")
    p.add_argument("--serve", type=int, metavar="PORT", help="no btd of ours: a phone for one that comes by TCP")
    p.add_argument("--seconds", type=int, default=30, help="with --serve: how long the phone plays")
    a = p.parse_args()
    if a.serve:
        return await serve(a)
    folder = tempfile.mkdtemp(prefix="btsim")
    link = LocalLink()
    radio = Radio("speaker", link=link, public_address=SPEAKER)
    chip = Realtek(a.firmware) if a.firmware else None
    if chip:
        radio.lmp_subversion = 0x8761  # what the chip says of itself while its firmware is missing
    adapter = Adapter(f"{folder}/hci", radio, chip)
    await adapter.listen()
    arguments = [
        "--hci",
        f"unix:{folder}/hci",
        "--store",
        f"{folder}/store",
        "--name",
        "Küche",
        "--log",
        f"{folder}/log",
    ]
    if chip:
        arguments += ["--usb", "2357:0604", "--firmware", a.firmware]
    print("log:", f"{folder}/log")

    print("-- the start")
    btd = Btd(a.btd, arguments)
    await btd.start()
    check("starts", (await btd.line("ready", 15)).upper().endswith(SPEAKER))
    if chip:
        check("the chip has its firmware", chip.running and chip.got == chip.want, f"{len(chip.got)} bytes")
    await btd.line("phones 0")
    check("nobody paired: pairing is on", await btd.line("pairing on"))

    first = Phone(link, "Phone A", "02:00:00:00:00:01")
    second = Phone(link, "Phone B", "02:00:00:00:00:02")
    await first.device.power_on()
    await second.device.power_on()

    print("-- the first phone")
    found = await first.find()
    check("is found, as a loudspeaker by its name", found.get(SPEAKER) == (0x240414, "Küche"), found)
    await first.connect()
    check("pairs", await btd.line("phones 1"))
    await first.control()
    check("is connected", (await btd.line("peer on")).upper().endswith(":01"))
    await btd.line("pairing off")
    check("pairing ends by itself", True)
    check("its name", (await btd.line("name")) == "name Phone A")
    check("title", (await btd.line("title")) == "title Für Elise")
    check("artist", (await btd.line("artist")) == "artist Ludwig van Beethoven")

    print("-- sound")
    btd.pcm = b""
    await first.play(a.tone, 4)
    check("the rate", (await btd.line("stream")) == "stream 44100")
    check("and its end", await btd.line("stop"))
    seconds = len(btd.pcm) / 4 / 44100
    check("all of it arrives", 3.7 < seconds < 4.3, f"{seconds:.2f} s, {max(btd.blocks)} bytes at most at once")
    tones = measure(btd.pcm)
    check("1 kHz on both sides", all(abs(f - 1000) < 1 for f, _ in tones), tones)
    check("the delay is told", first.delay == 3000, first.delay)

    print("-- the player")
    remote, player = first.remote, first.player
    ids = avc.PassThroughFrame.OperationId
    player.playback_status = avrcp.PlayStatus.PLAYING
    remote.notify_playback_status_changed(avrcp.PlayStatus.PLAYING)
    check("plays", await btd.line("status playing"))
    for line, key in (
        ("pause", ids.PAUSE),
        ("play", ids.PLAY),
        ("next", ids.FORWARD),
        ("prev", ids.BACKWARD),
        ("playpause", ids.PAUSE),
    ):
        btd.send(line)
        check(f"key {line}", (await asyncio.wait_for(player.keys.get(), 3)) == key)
        await asyncio.sleep(0.2)
    remote.title = "Título\nzwei"
    remote.notify_track_changed(1)
    check("the next title, on one line", (await btd.line("title")) == "title Título zwei")

    print("-- the volume")
    seen = asyncio.Queue()

    async def watch():
        async for v in remote.monitor_volume():
            seen.put_nowait(v)

    watcher = asyncio.create_task(watch())
    check("the phone learns it", (await asyncio.wait_for(seen.get(), 3)) == 64)
    btd.send("volume 90")
    check("from the speaker", (await asyncio.wait_for(seen.get(), 3)) == 90)
    await remote.send_avrcp_command(avc.CommandFrame.CommandType.CONTROL, avrcp.SetAbsoluteVolumeCommand(33))
    check("from the phone", (await btd.line("volume")) == "volume 33")

    print("-- strangers")
    check("isn't found any more", SPEAKER not in await second.find())
    try:
        await asyncio.wait_for(second.connect(), 5)
        refused = False
    except Exception as e:  # pylint: disable=broad-except
        refused = f"{type(e).__name__} {e}"
    check("can't pair", refused, refused)
    await asyncio.sleep(0.5)
    check("and says nothing of it", not [x for x in btd.lines if x.startswith("peer")], btd.lines)
    if second.connection and second.radio.classic_connections:
        await second.connection.disconnect()

    print("-- leaving and coming back")
    watcher.cancel()
    await first.connection.disconnect()
    check("goes", await btd.line("peer off"))
    await asyncio.sleep(0.3)
    first.new_remote()
    await first.connect()
    await first.control()
    check("comes back with its key", await btd.line("peer on"))
    check("without pairing", not [x for x in btd.lines if x == "pairing on"])

    print("-- btd starts again")
    check("quits", await btd.quit() == 0)
    await asyncio.sleep(0.5)
    check("and hangs up first", not first.radio.classic_connections, first.radio.classic_connections)
    if chip:
        chip.__init__(a.firmware)
    btd = Btd(a.btd, arguments)
    await btd.start()
    await btd.line("ready", 15)
    check("knows the phone", await btd.line("phones 1"))
    await asyncio.sleep(0.2)
    check("so doesn't pair", "pairing on" not in btd.lines, btd.lines)
    first.called.clear()
    btd.send("connect")
    await asyncio.wait_for(first.called.wait(), 5)
    check("calls the phone", True)
    await asyncio.sleep(1)

    print("-- a second phone")
    if first.radio.classic_connections:
        await first.connection.disconnect()
    await asyncio.sleep(0.5)
    first.new_remote()
    await first.connect()
    await first.control()
    await btd.line("peer on")
    btd.pcm = b""
    playing = asyncio.create_task(first.play(a.tone, 6))
    await btd.line("stream")
    btd.send("pairing on")
    await btd.line("pairing on")
    check("is found while the first plays", SPEAKER in await second.find())
    await second.connect()
    check("pairs", await btd.line("phones 2"))
    btd.lines.clear()
    try:
        await asyncio.wait_for(second.control(), 2)
    except Exception as e:  # pylint: disable=broad-except
        print("    refused:", type(e).__name__)
    await asyncio.sleep(1)
    check("doesn't take the speaker", not [x for x in btd.lines if x.startswith(("peer", "stop"))], btd.lines)
    await playing
    check("the first stops by itself", await btd.line("stop"))
    seconds = len(btd.pcm) / 4 / 44100
    check("all of its sound arrived", 5.7 < seconds < 6.3, f"{seconds:.2f} s")
    if second.radio.classic_connections:
        await second.connection.disconnect()
    await asyncio.sleep(0.3)
    second.new_remote()
    await second.connect()
    btd.lines.clear()
    await second.control()
    check("then it may", (await btd.line("peer on")).upper().endswith(":02"))
    btd.pcm = b""
    await second.play(a.tone, 2)
    check("and plays", await btd.line("stream") and await btd.line("stop"))
    seconds = len(btd.pcm) / 4 / 44100
    check("all of it arrives", 1.7 < seconds < 2.3, f"{seconds:.2f} s")
    btd.send("pause")
    check("its keys are its own", await asyncio.wait_for(second.player.keys.get(), 3) == ids.PAUSE)
    check("not the first's", first.player.keys.empty())

    print("-- forgetting")
    btd.send("pairing on")
    btd.send("pairing off")
    await btd.line("pairing off")
    btd.send("forget")
    check("forgets", await btd.line("phones 0"))
    check("and can be paired again", await btd.line("pairing on"))

    adapter.server.close()
    adapter.writer.close()
    check("the adapter goes: btd says so", (await asyncio.wait_for(btd.process.wait(), 5)) == 3)
    print(f"{checks} checks, all right")


asyncio.run(asyncio.wait_for(main(), 300))
