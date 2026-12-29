#!/usr/bin/env python3
"""The Denon's updates over the network and the way back, in the emulator: a speaker with an image flashed, its page asked
over HTTP as a browser would, versions that don't work, the plug pulled at the wrong moment.

  denon/tools/emu_update.py IMAGE_DIR [SCENARIO ...] [--jobs N]     all scenarios without a name

IMAGE_DIR: as emu_boot.py's, with system.cpio.gz too. Each scenario has its own emulator (in the Renode container, which
runs this file again with --inside) and leaves console.log, net.log and test.log in emu/run/update/SCENARIO. The first
run makes the two speakers they begin with: `base`, the image flashed, /data ours, both slots empty; `first`, after its
first update.
What it can't show: how long the real flash takes, and the real PIC at a restart.
"""

import argparse
import gzip
import hashlib
import http.client
import json
import os
import re
import shutil
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RUN = os.path.join(ROOT, "emu", "run", "update")
PORT = 8080  # in the container, each scenario its own


# ---- update files, made from the image's own system ----
def entries(cpio):
    at = 0
    while True:
        f = [int(cpio[at + 6 + 8 * i : at + 14 + 8 * i], 16) for i in range(13)]
        data = at + (110 + f[11] + 3 & ~3)
        end = data + (f[6] + 3 & ~3)
        name = cpio[at + 110 : at + 109 + f[11]].decode()
        yield name, f, cpio[data : data + f[6]], cpio[at:end]
        if name == "TRAILER!!!":
            return
        at = end


def package(images, version, change=None, kernel=None):
    """The system as VERSION. `change`: {path: new contents, None: without it}. The bytes of the update file."""
    out = []
    for name, f, data, raw in entries(gzip.decompress(open(os.path.join(images, "system.cpio.gz"), "rb").read())):
        if name == "usr/lib/zd1/kernel":
            kernel = kernel or data.decode().strip()
        new = (change or {}).get(name, data)
        if name == "usr/lib/os-release":
            new = re.sub(rb'VERSION_ID=".*?"', b'VERSION_ID="%s"' % version.encode(), data)
        if new is None:
            continue
        if new is not data:
            if f[1] & 0o170000 == 0o120000:  # a program's link becomes a program
                f[1] = 0o100755
            f[6] = len(new)
            head = b"070701" + b"".join(b"%08X" % x for x in f) + name.encode() + b"\0"
            raw = head + b"\0" * (-len(head) % 4) + new + b"\0" * (-len(new) % 4)
        out.append(raw)
    z = gzip.compress(b"".join(out), 6, mtime=0)
    return (
        b"DSD501-SYSTEM 1 %s %s %d %s\n"
        % (version.encode(), kernel.encode(), len(z), hashlib.sha256(z).hexdigest().encode())
        + z
    )


# ---- the speaker ----
class Failed(Exception):
    pass


def check(ok, what):
    print(("ok    " if ok else "WRONG ") + what, flush=True)
    if not ok:
        raise Failed(what)


class Speaker:
    """An emulator with `nand` in the speaker and `payload` in its app partition, switched on."""

    def __init__(self, run, nand, payload):
        sys.path.insert(0, os.path.join(ROOT, "emu"))
        from zemu import rig

        self.run, self.console = run, os.path.join(run, "console.log")
        self.seen = os.path.getsize(self.console) if os.path.exists(self.console) else 0
        self.monitor = subprocess.Popen(
            ["renode", "--disable-xwt", "--console"],
            stdin=subprocess.PIPE,
            stdout=open(os.path.join(run, "renode.log"), "a"),
            stderr=subprocess.STDOUT,
        )
        at = lambda f: "@" + os.path.join(run, f)  # noqa: E731
        self.part = os.path.join(run, "console.part")
        if os.path.exists(self.part):
            os.remove(self.part)
        for c in [
            "include @" + rig.models_file(),
            'mach create "cr870"',
            "machine LoadPlatformDescription @" + os.path.join(ROOT, "emu/renode/platforms/denon.repl"),
            "nand Load @" + nand,
            "uart1 CreateFileBackend %s true" % at("console.part"),
            "core Stage2Image @" + payload,
            "usernet LogFile " + at("net.log"),
            'usernet Forward "%d:80"' % PORT,
            "spis.denonpic LogFile " + at("pic.log"),
            "spis.denonpic PlayWaitS 1000000",
            "spis.denonpic Restarts true",
            'emulation SetGlobalQuantum "0.000200"',
            "core PowerGated false",
            "core PowerOnAtStart",
            "spis.denonpic Start",
            "start",
        ]:
            self.say(c)
        self.at = 0

    def say(self, command):
        self.monitor.stdin.write(command.encode() + b"\n")
        self.monitor.stdin.flush()

    def log(self):
        try:
            return open(self.part, "rb").read().replace(b"\r", b"")
        except FileNotFoundError:  # the emulator is about to make it
            return b""

    def wait(self, pattern, seconds=240):
        """The console's next line with it, after the last one waited for."""
        end = time.time() + seconds
        while time.time() < end:
            m = re.search(pattern.encode(), self.log()[self.at :])
            if m:
                self.at += m.end()
                print("      " + m.group().decode("latin1").strip(), flush=True)
                return m
            if self.monitor.poll() is not None:
                raise Failed("the emulator ended")
            time.sleep(0.3)
        raise Failed("not seen in %d s: %s" % (seconds, pattern))

    def sh(self, command, seconds=120):
        """A command on the console, its output."""
        n = str(time.time_ns())[-9:]
        for c in "%s; echo =$((%s+0))=\n" % (command, "1" + n):
            self.say("uart1 WriteChar %d" % (13 if c == "\n" else ord(c)))
            time.sleep(0.004)
        end, mark = time.time() + seconds, ("=1%s=" % n).encode()
        while time.time() < end:
            if mark in self.log()[self.at :]:
                got = self.log()[self.at :].split(mark)[0]
                return got.split(("1%s+0))=" % n).encode())[-1].decode("latin1").strip()
            time.sleep(0.2)
        raise Failed("no end of: " + command)

    def ask(self, path, body=None, seconds=300, cut=None):
        """(status, answer); (0, why) when the speaker doesn't answer. `cut`: the connection ends after so many bytes."""
        h = http.client.HTTPConnection("127.0.0.1", PORT, timeout=seconds)
        try:
            if body is None:
                h.request("GET", "/api/" + path)
            else:
                data = body if isinstance(body, bytes) else json.dumps(body).encode()
                h.putrequest("POST", "/api/" + path)
                h.putheader("X-Denon", "1")
                h.putheader("Content-Length", str(len(data)))
                h.endheaders()
                h.send(data[:cut])
                if cut:
                    return 0, "cut"
            r = h.getresponse()
            return r.status, json.loads(r.read())
        except (OSError, http.client.HTTPException, ValueError) as e:
            return 0, str(e)
        finally:
            h.close()

    def system(self, seconds=240):
        """What the page shows of the versions, once it answers."""
        end = time.time() + seconds
        while time.time() < end:
            status, v = self.ask("settings", seconds=10)
            if status == 200:
                return v["system"]
            if status:
                raise Failed("the page: %d %s" % (status, v))
            time.sleep(1)
        raise Failed("the page doesn't answer")

    def update(self, file, cut=None):
        t = time.time()
        r = self.ask("update", file, 900, cut)
        print("      update: %s in %d s" % (r, time.time() - t), flush=True)
        return r

    def off(self, nand="after.bin"):
        """The plug pulled: what the flash holds now, as a file."""
        to = os.path.join(self.run, nand)
        if os.path.exists(to):
            os.remove(to)
        for c in ("pause", "nand Save @" + to, "quit"):
            self.say(c)
        try:
            self.monitor.wait(90)
        except subprocess.TimeoutExpired:
            self.monitor.kill()
        with open(self.console, "ab") as f:
            f.write(b"\n===== switched on =====\n" + self.log())
        return to


UP = r"\[os\] slots: [^\n]*\n"


def keep(made, name):
    for more in ("", ".oob"):  # the emulator keeps the spare areas in a file of their own
        os.replace(made + more, os.path.join(RUN, name + more))


class Test:
    def __init__(self, images, run):
        self.images, self.run, self.speaker = images, run, None
        self.payload = os.path.join(images, "payload.bin")

    def on(self, nand, payload=None):
        self.speaker = Speaker(self.run, nand, payload or self.payload)
        return self.speaker

    def again(self):
        """Unplugged and plugged in."""
        return self.on(self.speaker.off())

    def base(self):
        return self.on(os.path.join(RUN, "base.bin"))

    def with_good(self):
        """A speaker with an update that works."""
        s = self.on(os.path.join(RUN, "good.bin"))
        s.wait("starting slot a\n")
        s.system()
        return s

    def good(self, s, slot, seconds=400):
        """The system in `slot` runs and is confirmed."""
        end = time.time() + seconds
        while time.time() < end:
            v = s.system()
            if v["running"] == v["good"] == slot and not v["trial"]:
                check(True, "slot %s does its work" % slot)
                return v
            time.sleep(1)
        raise Failed("slot %s isn't confirmed: %s" % (slot, v))

    def confirmed(self, s):
        """This start counts as one that got there."""
        end = time.time() + 300
        while time.time() < end:
            if "starts=0" in s.sh("zd1-slot plan"):
                return check(True, "this start is confirmed")
            time.sleep(1)
        raise Failed("this start isn't confirmed")

    def first(self):
        """The first update of a speaker fresh from the flash; what the others begin with."""
        s = self.base()
        s.wait(UP)
        s.system()
        check(s.update(package(self.images, "v2")) == (200, {"version": "v2"}), "installed")
        s.wait("starting slot a, on trial")
        v = self.good(s, "a")
        check((v["a"], v["b"], v["failed"]) == ("v2", None, ""), "v2 runs: %s" % v)
        keep(s.off("good.tmp"), "good.bin")

    # ---- what is tried ----
    def works(self):
        """An update, a second one, the version before, the rescue by hand."""
        s = self.with_good()
        print(s.sh("free; mount; ls /; zd1-slot plan; cat /run/zd1/cmdline; zd1-ctl status"), flush=True)
        self.good(s, "a")
        check(s.update(package(self.images, "v3"))[0] == 200, "the next one")
        s.wait("starting slot b, on trial")
        v = self.good(s, "b")
        check((v["running"], v["a"], v["b"]) == ("b", "v2", "v3"), "v3 runs, v2 is kept: %s" % v)
        check(s.ask("start", {"slot": "a"})[0] == 200, "back to v2")
        s.wait("starting slot a, on trial")
        self.good(s, "a")
        check(s.ask("start", {"slot": "rescue"})[0] == 200, "the rescue")
        s.wait("the system in the app partition")
        check(s.system()["running"] == "rescue", "the rescue runs")
        s = self.again()
        s.wait("starting slot a\n")

    def refused(self):
        """Files that must not get in; what ran goes on, also after a restart."""
        s = self.with_good()
        good = package(self.images, "v3")
        flipped = bytearray(good)
        flipped[len(good) // 2] ^= 1
        for what, file, word in (
            ("a kernel it isn't for", package(self.images, "v3", kernel="dsd501-other"), "Systemkern"),
            ("another file", b"PK\x03\x04" + b"x" * 50000, "keine Update-Datei"),
            ("a newer format", good.replace(b"SYSTEM 1 ", b"SYSTEM 2 ", 1), "neuere Firmware"),
            ("a bit turned", bytes(flipped), "bisherige"),
            ("too short", good[:-70000], "bisherige"),
            ("without its init", package(self.images, "v3", {"bin/init": None}), "bisherige"),
        ):
            status, v = s.update(file)
            check(status == 400 and word in v["error"], what)
            now = s.system()
            check((now["running"], now["b"]) == ("a", None), "nothing there, v2 runs")
        s = self.again()
        s.wait("starting slot a\n")
        self.good(s, "a")

    def cut(self):
        """The connection lost, then the plug pulled while an update is written: with a good version, and without."""
        s = self.with_good()
        new = package(self.images, "v3")
        s.update(new, cut=len(new) // 2)
        time.sleep(15)
        check(s.system()["b"] is None, "half of it isn't one")
        s.update(new, cut=len(new) // 2)
        time.sleep(3)
        s = self.again()
        s.wait("starting slot a\n")
        self.good(s, "a")
        check(s.update(new)[0] == 200, "then whole")
        s.wait("starting slot b, on trial")
        self.good(s, "b")

    def cut_first(self):
        """The plug pulled during the very first update."""
        s = self.base()
        s.wait(UP)
        s.system()
        new = package(self.images, "v2")
        s.update(new, cut=len(new) // 3)
        time.sleep(3)
        s = self.again()
        s.wait("the system in the app partition")
        v = s.system()
        check((v["running"], v["a"]) == ("rescue", None), "the rescue: %s" % v)

    def _broken(self, change, first, why, seconds=600, pull=None):
        """A version that installs and doesn't work: `first`, without a good one before it."""
        s = self.base() if first else self.with_good()
        if first:
            s.wait(UP)
            s.system()
        slot = "a" if first else "b"
        check(s.update(package(self.images, "bad", change))[0] == 200, "installed")
        s.wait("starting slot %s, on trial" % slot)
        if pull:
            s.wait(pull)
            time.sleep(10)
            s = self.again()
        s.wait(r"slots: the rescue \(a %s\)" % why if first else "starting slot a\n", seconds)
        v = s.system()
        check((v["running"], v["failed"]) == ("rescue" if first else "a", "%s %s" % (slot, why)), "back: %s" % v)
        s = self.again()
        s.wait(UP)
        check(s.system()["running"] == ("rescue" if first else "a"), "and stays")

    def init_ends(self):
        """Its process 1 ends: the kernel panics and restarts."""
        self._broken({"bin/init": b"#!/bin/sh\necho INIT ENDS\nexit 1\n"}, False, "start")

    def init_ends_first(self):
        self._broken({"bin/init": b"#!/bin/sh\necho INIT ENDS\nexit 1\n"}, True, "start")

    def init_hangs(self):
        """Nothing restarts it: the plug."""
        self._broken(
            {"bin/init": b"#!/bin/sh\necho INIT HANGS\nwhile :; do sleep 9; done\n"}, True, "start", pull="INIT HANGS"
        )

    def no_page(self):
        """It runs, but without its page nobody could update it again."""
        self._broken({"usr/bin/denon-web": b"#!/bin/sh\nsleep 99999\n"}, False, "web", 1500)

    def stuck(self):
        """The good one doesn't get there any more: the rescue the fourth time, then another try."""
        s = self.with_good()
        self.confirmed(s)
        for _ in range(3):
            s = self.again()
            s.wait("starting slot a\n")
        s = self.again()
        s.wait(r"slots: the rescue \(a stuck\)")
        check(s.system()["failed"] == "a stuck", "the page says it")
        s = self.again()
        s.wait("starting slot a\n")
        self.confirmed(s)
        check(s.system()["failed"] == "", "all well again")

    def flashed(self):
        """Another image flashed over the serial console wins over the slots, and takes updates as before."""
        s = self.with_good()
        other = os.path.join(self.run, "other.bin")
        data = open(self.payload, "rb").read()
        check(data.count(b"zd1.image=") == 1, "the payload names its image")
        at = data.index(b"zd1.image=") + 10
        open(other, "wb").write(data[:at] + (b"0" if data[at : at + 1] != b"0" else b"1") + data[at + 1 :])
        s = self.on(s.off(), other)
        s.wait("the system in the app partition")
        v = s.system()
        check((v["running"], v["good"]) == ("rescue", None), "the flashed one: %s" % v)
        check(s.update(package(self.images, "v3"))[0] == 200, "an update")
        s.wait("on trial")
        self.good(s, "a")


SCENARIOS = [
    n
    for n, f in vars(Test).items()
    if callable(f) and n[0] != "_" and n not in ("on", "again", "base", "with_good", "good", "first", "confirmed")
]


def make_base(images, run):
    """The speaker after its first flash, /data made ours on the console as README.md says."""
    s = Speaker(run, os.path.join(images, "nand_os.bin"), os.path.join(images, "payload.bin"))
    s.wait(r"\[os\] up", 300)
    print(
        s.sh(
            "umount /data; zd1-slot erase data; mount -t jffs2 /dev/mtdblock3 /data && touch /data/.zd1-data && "
            "mkdir -p /data/zd1 && echo protect=off >/data/zd1/web; umount /data; sync"
        ),
        flush=True,
    )
    keep(s.off("base.tmp"), "base.bin")


def inside(images, name):
    run = os.path.join(RUN, name)
    t = Test(images, run)
    try:
        if name == "base":
            make_base(images, run)
        else:
            getattr(t, name)()
            if t.speaker.monitor.poll() is None:
                t.speaker.monitor.kill()
        print("PASS", flush=True)
    except Failed as e:
        if t.speaker:
            print(t.speaker.log()[-2500:].decode("latin1"), flush=True)
            t.speaker.off()
        print("FAIL: %s" % e, flush=True)
        sys.exit(1)


def scenario(images, name):
    run = os.path.join(RUN, name)
    shutil.rmtree(run, ignore_errors=True)
    os.makedirs(run)
    start = time.time()
    with open(os.path.join(run, "test.log"), "w") as log:
        r = subprocess.run(
            [
                "docker",
                "run",
                "--rm",
                "-v",
                "%s:%s" % (ROOT, ROOT),
                "-w",
                ROOT,
                "-e",
                "DOTNET_TieredPGO=0",
                "-e",
                "ZEMU_MODELS_CS=1",
                "renode-denon:1.17.0",
                "python3",
                os.path.abspath(__file__),
                images,
                name,
                "--inside",
            ],
            stdout=log,
            stderr=subprocess.STDOUT,
        )
    print(
        "%-16s %s  %d s"
        % (name, "PASS" if r.returncode == 0 else "FAIL, see " + os.path.join(run, "test.log"), time.time() - start),
        flush=True,
    )
    return r.returncode == 0


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("images")
    p.add_argument("scenarios", nargs="*", metavar="SCENARIO", help=" ".join(SCENARIOS))
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--inside", action="store_true", help=argparse.SUPPRESS)
    a = p.parse_args()
    images = os.path.abspath(a.images)
    if a.inside:
        return inside(images, a.scenarios[0])
    begin = ["base", "first"]
    names = a.scenarios or begin + SCENARIOS
    if set(names) - set(SCENARIOS + begin):
        p.error("scenarios: " + " ".join(begin + SCENARIOS))
    for n, made in zip(begin, ("base.bin", "good.bin")):
        if (n in names or not os.path.exists(os.path.join(RUN, made))) and not scenario(images, n):
            sys.exit(1)
    with ThreadPoolExecutor(a.jobs) as pool:
        ok = list(pool.map(lambda n: scenario(images, n), [n for n in names if n not in begin]))
    sys.exit(0 if all(ok) else 1)


if __name__ == "__main__":
    main()
