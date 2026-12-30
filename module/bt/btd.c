/*
 * btd: the speaker as a Bluetooth loudspeaker (A2DP sink, AVRCP), on BlueKitchen's BTstack. It knows nothing of the
 * speaker: denon-bt (module/os/apps/denon-bt) starts it, plays what it decodes and passes keys and the volume.
 *
 *     btd --hci /dev/bthci0 | unix:PATH | tcp:ADDRESS:PORT  --store FILE  --firmware DIR  --name NAME  [--log FILE]
 *
 * --hci: the adapter (module/bthci), or a socket that speaks H4 (the tests' phone, denon/tools/bt_sim.py). --store: the
 * paired phones. --firmware: Realtek's files, for adapters whose chip starts without its firmware (RTL8761BU).
 *
 * stdout, binary: TYPE, LENGTH (16 bits, little endian), DATA.
 *   'P'  samples: signed 16 bits, little endian, two channels
 *   'E'  a line:
 *     ready ADDRESS         the adapter runs
 *     pairing on|off        phones can find and pair with it
 *     phones N              how many are paired
 *     peer on ADDRESS       a phone is connected     peer off
 *     name NAME             its name
 *     stream RATE           samples follow, at this rate      stop   none for now
 *     status playing|paused what its player says
 *     volume N              set on the phone, 0-127
 *     title TEXT, artist TEXT
 * stdin, a line each:
 *     play, pause, playpause, next, prev     the phone's player
 *     volume N                               the speaker's, for the phone to show, 0-127
 *     pairing on|off
 *     connect               call the last phone
 *     disconnect
 *     forget                all paired phones
 *     name NAME
 *     quit                  (as its end does)
 *
 * Who may connect: a paired phone always; another one only while pairing is on (it is while none is paired), and then
 * without a code: the speaker has nothing to show one on that a person would look at.
 *
 * One phone at a time has the speaker. While it plays another one may pair, but is sent away; once it doesn't, the next
 * one to connect takes its place.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <inttypes.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <unistd.h>

#include "bluetooth_company_id.h"
#include "btstack_event.h"
#include "btstack_memory.h"
#include "btstack_run_loop.h"
#include "btstack_util.h"
#include "classic/a2dp_sink.h"
#include "classic/avdtp_sink.h"
#include "classic/avdtp_util.h"
#include "classic/avrcp.h"
#include "classic/avrcp_controller.h"
#include "classic/avrcp_target.h"
#include "classic/btstack_sbc_bluedroid.h"
#include "classic/device_id_server.h"
#include "classic/sdp_server.h"
#include "classic/sdp_util.h"
#include "gap.h"
#include "hci.h"
#include "l2cap.h"
#include "btstack_chipset_realtek.h"
#include "btstack_run_loop_posix.h"
#include "btstack_tlv_posix.h"
#include "classic/btstack_link_key_db_tlv.h"
#include "hci_dump_posix_fs.h"

#ifdef __linux__
#include "bthci.h"
#endif

#define FRAMES_MAX    128 /* of an SBC frame */
#define PACKET_FRAMES (16 * FRAMES_MAX)
/* What the phone should allow for (video): from our samples' arrival to the ear, in 0.1 ms; zd1-audio's prebuffer, half
 * a packet, and ALSA's part */
#define DELAY    3000
#define TAG_LAST 0x44424c31 /* "DBL1": the last phone's address in the store */

static struct {
    int hci;
    const char *store, *firmware;
    char name[64];
} opt = {.hci = -1, .firmware = "/lib/firmware/rtl_bt"};

/* ---- to denon-bt ---- */

static int report_fd; /* our stdout; BTstack's printf has the other one */

static void put(char type, const void *data, size_t n) {
    uint8_t head[3] = {(uint8_t)type, (uint8_t)n, (uint8_t)(n >> 8)};
    struct iovec v[2] = {{head, 3}, {(void *)data, n}};
    size_t left = 3 + n;

    while (left) {
        ssize_t w = writev(report_fd, v[0].iov_len ? v : v + 1, v[0].iov_len ? 2 : 1);

        if (w < 0 && errno == EINTR)
            continue;
        if (w <= 0)
            exit(0); /* nobody listens any more */
        left -= (size_t)w;
        for (int i = 0; i < 2 && w; i++) {
            size_t k = (size_t)w < v[i].iov_len ? (size_t)w : v[i].iov_len;

            v[i].iov_base = (char *)v[i].iov_base + k;
            v[i].iov_len -= k;
            w -= (ssize_t)k;
        }
    }
}

static void say(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *format, ...) {
    char s[600];
    va_list a;

    va_start(a, format);
    int n = vsnprintf(s, sizeof s, format, a);
    va_end(a);
    if (n >= (int)sizeof s)
        n = sizeof s - 1;
    /* one line, whatever a phone calls its songs */
    for (int i = 0; i < n; i++)
        if ((uint8_t)s[i] < ' ')
            s[i] = ' ';
    put('E', s, (size_t)n);
}

/* ---- the adapter: H4 on a file ---- */

static void (*hci_handler)(uint8_t type, uint8_t *packet, uint16_t size);
static btstack_data_source_t hci_source;
static uint8_t hci_store[HCI_INCOMING_PRE_BUFFER_SIZE + 2048];
static uint8_t *const hci_packet = hci_store + HCI_INCOMING_PRE_BUFFER_SIZE;
static uint8_t hci_type;
static unsigned hci_have; /* of the packet, its type byte not counted */

static void hci_lost(const char *what) {
    fprintf(stderr, "btd: the adapter: %s: %s\n", what, errno ? strerror(errno) : "closed");
    exit(3);
}

/* How much of the packet is known to belong to it */
static unsigned hci_want(void) {
    switch (hci_type) {
    case HCI_EVENT_PACKET:
        return hci_have < 2 ? 2 : 2u + hci_packet[1];
    case HCI_ACL_DATA_PACKET:
        return hci_have < 4 ? 4 : 4u + little_endian_read_16(hci_packet, 2);
    default:
        return 0;
    }
}

static void hci_bytes(const uint8_t *p, size_t n) {
    while (n) {
        if (!hci_type) {
            hci_type = *p++;
            n--;
            hci_have = 0;
            if (!hci_want()) {
                errno = EPROTO;
                hci_lost("not H4");
            }
            continue;
        }
        unsigned want = hci_want();
        if (want > sizeof hci_store - HCI_INCOMING_PRE_BUFFER_SIZE) {
            errno = EMSGSIZE;
            hci_lost("a packet");
        }
        size_t k = want - hci_have < n ? want - hci_have : n;
        memcpy(hci_packet + hci_have, p, k);
        hci_have += (unsigned)k;
        p += k;
        n -= k;
        if (hci_have == hci_want()) {
            uint8_t type = hci_type;

            hci_type = 0;
            hci_handler(type, hci_packet, (uint16_t)hci_have);
        }
    }
}

static void hci_readable(btstack_data_source_t *ds, btstack_data_source_callback_type_t type) {
    uint8_t b[4096];

    UNUSED(type);
    errno = 0;
    ssize_t n = read(ds->source.fd, b, sizeof b);
    if (n > 0)
        hci_bytes(b, (size_t)n);
    else if (n == 0 || (errno != EAGAIN && errno != EINTR))
        hci_lost("read");
}

static int transport_open(void) {
    btstack_run_loop_set_data_source_fd(&hci_source, opt.hci);
    btstack_run_loop_set_data_source_handler(&hci_source, hci_readable);
    btstack_run_loop_enable_data_source_callbacks(&hci_source, DATA_SOURCE_CALLBACK_READ);
    btstack_run_loop_add_data_source(&hci_source);
    return 0;
}
static int transport_close(void) {
    btstack_run_loop_remove_data_source(&hci_source);
    return 0;
}
static void transport_register(void (*handler)(uint8_t type, uint8_t *packet, uint16_t size)) { hci_handler = handler; }
static int transport_send(uint8_t type, uint8_t *packet, int size) {
    uint8_t b[1 + 2048];

    if (size > (int)sizeof b - 1)
        return -1;
    b[0] = type;
    memcpy(b + 1, packet, (size_t)size);
    errno = 0;
    /* the driver takes a packet a write */
    ssize_t n = write(opt.hci, b, (size_t)size + 1);
    if (n != size + 1)
        hci_lost("write");
    return 0;
}
/* no can_send_packet_now: a packet is gone when send returns */
static const hci_transport_t transport = {
    .name = "H4 file",
    .open = transport_open,
    .close = transport_close,
    .register_packet_handler = transport_register,
    .send_packet = transport_send,
};

/* ---- the state ---- */

static const btstack_tlv_t *tlv;
static btstack_tlv_posix_t tlv_context;
static bool working, pairing, asked_pairing, quitting;
static bd_addr_t peer; /* the phone with a stream or control connection */
static bool peer_on;
static uint16_t a2dp_cid, avrcp_cid;
static uint8_t seid;
static uint8_t volume = 64;
static bool streaming, playing;
static uint32_t rate;

static btstack_sbc_decoder_bluedroid_t sbc_context;
static const btstack_sbc_decoder_t *sbc;
static int16_t pcm[PACKET_FRAMES * 2];
static unsigned pcm_frames;

static int phones(void) {
    btstack_link_key_iterator_t it;
    bd_addr_t a;
    link_key_t k;
    link_key_type_t t;
    int n = 0;

    if (!gap_link_key_iterator_init(&it))
        return 0;
    while (gap_link_key_iterator_get_next(&it, a, k, &t))
        n++;
    gap_link_key_iterator_done(&it);
    return n;
}

static void set_pairing(void) {
    int n = phones();
    bool on = asked_pairing || n == 0;

    gap_set_bondable_mode(on);
    gap_discoverable_control(on);
    say("phones %d", n);
    if (on != pairing) {
        pairing = on;
        say("pairing %s", on ? "on" : "off");
    }
}

static void peer_is(const bd_addr_t address) {
    if (peer_on && !bd_addr_cmp(peer, address))
        return;
    peer_on = true;
    bd_addr_copy(peer, address);
    say("peer on %s", bd_addr_to_str(peer));
    tlv->store_tag(&tlv_context, TAG_LAST, peer, sizeof peer);
    gap_remote_name_request(peer, 0, 0);
    /* it pairs or is paired: done with looking for others */
    asked_pairing = false;
    set_pairing();
}

static void peer_gone(void) {
    if (peer_on && !a2dp_cid && !avrcp_cid) {
        peer_on = false;
        say("peer off");
    }
}

/* Whether the phone at `address` may have the speaker. If another one has it and doesn't play, that one leaves. */
static bool may_come(const bd_addr_t address) {
    uint16_t sound = a2dp_cid, keys = avrcp_cid;

    if (!peer_on || !bd_addr_cmp(peer, address))
        return true;
    if (streaming)
        return false;
    a2dp_cid = avrcp_cid = 0; /* what still comes from it isn't the phone's any more */
    playing = false;
    peer_gone();
    if (sound)
        a2dp_sink_disconnect(sound);
    if (keys)
        avrcp_disconnect(keys);
    return true;
}

/* An A2DP or AVRCP event's connection: in all but the one that establishes it at the same place. */
static uint16_t cid_of(const uint8_t *e) { return little_endian_read_16(e, 3); }

/* ---- the sound ---- */

static void decoded(int16_t *data, int frames, int channels, int sample_rate, void *context) {
    UNUSED(sample_rate);
    UNUSED(context);
    for (int i = 0; i < frames && pcm_frames < PACKET_FRAMES; i++, pcm_frames++) {
        pcm[2 * pcm_frames] = data[i * channels];
        pcm[2 * pcm_frames + 1] = data[i * channels + channels - 1];
    }
}

static void media(uint8_t local_seid, uint8_t *p, uint16_t size) {
    UNUSED(local_seid);
    /* RTP: 12 bytes, the sources it was mixed from, an extension; then a byte: fragmented, or how many frames */
    unsigned at = 12;

    if (!streaming || size < at + 1)
        return;
    at += 4u * (p[0] & 0x0f);
    if (p[0] & 0x10) {
        if (size < at + 4)
            return;
        at += 4 + 4u * big_endian_read_16(p, (int)at + 2);
    }
    if (size <= at + 1 || p[at] & 0x80)
        return;
    at++;
    pcm_frames = 0;
    sbc->decode_signed_16(&sbc_context, 0, p + at, (uint16_t)(size - at));
    if (pcm_frames)
        put('P', pcm, pcm_frames * 4);
}

static void stream(bool on) {
    if (on == streaming)
        return;
    streaming = on;
    if (on) {
        sbc = btstack_sbc_decoder_bluedroid_init_instance(&sbc_context);
        sbc->configure(&sbc_context, SBC_MODE_STANDARD, decoded, NULL);
        say("stream %" PRIu32, rate);
    } else {
        say("stop");
    }
}

static void a2dp_event(uint8_t type, uint16_t channel, uint8_t *e, uint16_t size) {
    bd_addr_t a;
    uint16_t cid;

    UNUSED(channel);
    UNUSED(size);
    if (type != HCI_EVENT_PACKET || hci_event_packet_get_type(e) != HCI_EVENT_A2DP_META)
        return;
    switch (e[2]) {
    case A2DP_SUBEVENT_SIGNALING_CONNECTION_ESTABLISHED:
        if (a2dp_subevent_signaling_connection_established_get_status(e))
            break;
        cid = a2dp_subevent_signaling_connection_established_get_a2dp_cid(e);
        a2dp_subevent_signaling_connection_established_get_bd_addr(e, a);
        if (!may_come(a)) {
            a2dp_sink_disconnect(cid);
            break;
        }
        a2dp_cid = cid;
        peer_is(a);
        break;
    case A2DP_SUBEVENT_SIGNALING_MEDIA_CODEC_SBC_CONFIGURATION:
        if (cid_of(e) == a2dp_cid)
            rate = a2dp_subevent_signaling_media_codec_sbc_configuration_get_sampling_frequency(e);
        break;
    case A2DP_SUBEVENT_STREAM_ESTABLISHED:
        if (a2dp_subevent_stream_established_get_status(e))
            break;
        a2dp_sink_delay_report(a2dp_subevent_stream_established_get_a2dp_cid(e), seid, DELAY);
        break;
    case A2DP_SUBEVENT_STREAM_STARTED:
        if (cid_of(e) == a2dp_cid)
            stream(true);
        break;
    case A2DP_SUBEVENT_STREAM_SUSPENDED:
    case A2DP_SUBEVENT_STREAM_STOPPED:
    case A2DP_SUBEVENT_STREAM_RELEASED:
        if (cid_of(e) == a2dp_cid)
            stream(false);
        break;
    case A2DP_SUBEVENT_SIGNALING_CONNECTION_RELEASED:
        if (cid_of(e) != a2dp_cid)
            break;
        stream(false);
        a2dp_cid = 0;
        peer_gone();
        break;
    default:
        break;
    }
}

/* ---- the player and the volume ---- */

static void avrcp_event(uint8_t type, uint16_t channel, uint8_t *e, uint16_t size) {
    bd_addr_t a;
    uint16_t cid;

    UNUSED(channel);
    UNUSED(size);
    if (type != HCI_EVENT_PACKET || hci_event_packet_get_type(e) != HCI_EVENT_AVRCP_META)
        return;
    switch (e[2]) {
    case AVRCP_SUBEVENT_CONNECTION_ESTABLISHED:
        if (avrcp_subevent_connection_established_get_status(e))
            break;
        cid = avrcp_subevent_connection_established_get_avrcp_cid(e);
        avrcp_subevent_connection_established_get_bd_addr(e, a);
        if (!may_come(a)) {
            avrcp_disconnect(cid);
            break;
        }
        avrcp_cid = cid;
        peer_is(a);
        avrcp_target_support_event(avrcp_cid, AVRCP_NOTIFICATION_EVENT_VOLUME_CHANGED);
        avrcp_target_volume_changed(avrcp_cid, volume);
        avrcp_controller_get_supported_events(avrcp_cid);
        break;
    case AVRCP_SUBEVENT_CONNECTION_RELEASED:
        if (cid_of(e) != avrcp_cid)
            break;
        avrcp_cid = 0;
        playing = false;
        peer_gone();
        break;
    default:
        break;
    }
}

static void avrcp_controller_event(uint8_t type, uint16_t channel, uint8_t *e, uint16_t size) {
    static uint16_t events;

    UNUSED(channel);
    UNUSED(size);
    if (type != HCI_EVENT_PACKET || hci_event_packet_get_type(e) != HCI_EVENT_AVRCP_META || !avrcp_cid ||
        cid_of(e) != avrcp_cid)
        return;
    switch (e[2]) {
    case AVRCP_SUBEVENT_GET_CAPABILITY_EVENT_ID:
        events |= (uint16_t)(1u << avrcp_subevent_get_capability_event_id_get_event_id(e));
        break;
    case AVRCP_SUBEVENT_GET_CAPABILITY_EVENT_ID_DONE: {
        static const avrcp_notification_event_id_t want[] = {
            AVRCP_NOTIFICATION_EVENT_PLAYBACK_STATUS_CHANGED,
            AVRCP_NOTIFICATION_EVENT_TRACK_CHANGED,
            AVRCP_NOTIFICATION_EVENT_NOW_PLAYING_CONTENT_CHANGED,
        };
        for (unsigned i = 0; i < sizeof want / sizeof *want; i++)
            if (events & 1u << want[i])
                avrcp_controller_enable_notification(avrcp_cid, want[i]);
        events = 0;
        avrcp_controller_get_now_playing_info(avrcp_cid);
        break;
    }
    case AVRCP_SUBEVENT_NOTIFICATION_PLAYBACK_STATUS_CHANGED:
        playing =
            avrcp_subevent_notification_playback_status_changed_get_play_status(e) == AVRCP_PLAYBACK_STATUS_PLAYING;
        say("status %s", playing ? "playing" : "paused");
        break;
    case AVRCP_SUBEVENT_NOTIFICATION_TRACK_CHANGED:
    case AVRCP_SUBEVENT_NOTIFICATION_NOW_PLAYING_CONTENT_CHANGED:
        avrcp_controller_get_now_playing_info(avrcp_cid);
        break;
    case AVRCP_SUBEVENT_NOW_PLAYING_TITLE_INFO:
        say("title %.*s", avrcp_subevent_now_playing_title_info_get_value_len(e),
            (const char *)avrcp_subevent_now_playing_title_info_get_value(e));
        break;
    case AVRCP_SUBEVENT_NOW_PLAYING_ARTIST_INFO:
        say("artist %.*s", avrcp_subevent_now_playing_artist_info_get_value_len(e),
            (const char *)avrcp_subevent_now_playing_artist_info_get_value(e));
        break;
    default:
        break;
    }
}

static void set_volume(int v, bool tell_phone) {
    volume = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
    if (avrcp_cid && tell_phone)
        avrcp_target_volume_changed(avrcp_cid, volume);
}

static void avrcp_target_event(uint8_t type, uint16_t channel, uint8_t *e, uint16_t size) {
    UNUSED(channel);
    UNUSED(size);
    if (type != HCI_EVENT_PACKET || hci_event_packet_get_type(e) != HCI_EVENT_AVRCP_META || !avrcp_cid ||
        cid_of(e) != avrcp_cid)
        return;
    switch (e[2]) {
    case AVRCP_SUBEVENT_NOTIFICATION_VOLUME_CHANGED:
        set_volume(avrcp_subevent_notification_volume_changed_get_absolute_volume(e), false);
        say("volume %d", volume);
        break;
    case AVRCP_SUBEVENT_OPERATION: { /* a phone without absolute volume */
        int id = avrcp_subevent_operation_get_operation_id(e);

        if (!avrcp_subevent_operation_get_button_pressed(e) ||
            (id != AVRCP_OPERATION_ID_VOLUME_UP && id != AVRCP_OPERATION_ID_VOLUME_DOWN))
            break;
        set_volume(volume + (id == AVRCP_OPERATION_ID_VOLUME_UP ? 6 : -6), true);
        say("volume %d", volume);
        break;
    }
    default:
        break;
    }
}

/* ---- the adapter's events ---- */

static btstack_packet_callback_registration_t hci_callback;

static void hci_event(uint8_t type, uint16_t channel, uint8_t *e, uint16_t size) {
    bd_addr_t a;

    UNUSED(channel);
    UNUSED(size);
    if (type != HCI_EVENT_PACKET)
        return;
    switch (hci_event_packet_get_type(e)) {
    case BTSTACK_EVENT_STATE:
        if (btstack_event_state_get_state(e) == HCI_STATE_WORKING) {
            working = true;
            gap_local_bd_addr(a);
            say("ready %s", bd_addr_to_str(a));
            set_pairing();
        } else if (btstack_event_state_get_state(e) == HCI_STATE_OFF && quitting) {
            exit(0);
        }
        break;
    case HCI_EVENT_PIN_CODE_REQUEST: /* from before 2007: the code everyone knows, and only while pairing */
        hci_event_pin_code_request_get_bd_addr(e, a);
        if (pairing)
            gap_pin_code_response(a, "0000");
        else
            gap_pin_code_negative(a);
        break;
    case HCI_EVENT_USER_CONFIRMATION_REQUEST:
        hci_event_user_confirmation_request_get_bd_addr(e, a);
        if (pairing)
            gap_ssp_confirmation_response(a);
        else
            gap_ssp_confirmation_negative(a);
        break;
    case HCI_EVENT_LINK_KEY_NOTIFICATION:
        say("phones %d", phones());
        break;
    case HCI_EVENT_REMOTE_NAME_REQUEST_COMPLETE:
        hci_event_remote_name_request_complete_get_bd_addr(e, a);
        if (!hci_event_remote_name_request_complete_get_status(e) && peer_on && !bd_addr_cmp(a, peer))
            say("name %.248s", hci_event_remote_name_request_complete_get_remote_name(e));
        break;
    default:
        break;
    }
}

/* ---- from denon-bt ---- */

static void quit(void) {
    if (quitting)
        return;
    quitting = true;
    if (working)
        hci_power_control(HCI_POWER_OFF); /* the phone hears that we go */
    else
        exit(0);
}

static void set_name(const char *name) {
    snprintf(opt.name, sizeof opt.name, "%s", name);
    gap_set_local_name(opt.name);
}

static void command(char *s) {
    char *arg = strchr(s, ' ');

    if (arg)
        *arg++ = 0;
    else
        arg = s + strlen(s);
    if (!strcmp(s, "quit")) {
        quit();
    } else if (!strcmp(s, "volume")) {
        set_volume(atoi(arg), true);
    } else if (!strcmp(s, "name")) {
        set_name(arg);
    } else if (!working) {
        return;
    } else if (!strcmp(s, "pairing")) {
        asked_pairing = !strcmp(arg, "on");
        set_pairing();
    } else if (!strcmp(s, "connect")) {
        bd_addr_t a;
        uint16_t cid;

        if (!peer_on && phones() && tlv->get_tag(&tlv_context, TAG_LAST, a, sizeof a) == sizeof a)
            a2dp_sink_establish_stream(a, &cid);
    } else if (!strcmp(s, "disconnect")) {
        if (a2dp_cid)
            a2dp_sink_disconnect(a2dp_cid);
        if (avrcp_cid)
            avrcp_disconnect(avrcp_cid);
    } else if (!strcmp(s, "forget")) {
        gap_delete_all_link_keys();
        tlv->delete_tag(&tlv_context, TAG_LAST);
        if (a2dp_cid)
            a2dp_sink_disconnect(a2dp_cid);
        if (avrcp_cid)
            avrcp_disconnect(avrcp_cid);
        set_pairing();
    } else if (!avrcp_cid) {
        return;
    } else if (!strcmp(s, "play") || (!strcmp(s, "playpause") && !playing)) {
        avrcp_controller_play(avrcp_cid);
    } else if (!strcmp(s, "pause") || !strcmp(s, "playpause")) {
        avrcp_controller_pause(avrcp_cid);
    } else if (!strcmp(s, "next")) {
        avrcp_controller_forward(avrcp_cid);
    } else if (!strcmp(s, "prev")) {
        avrcp_controller_backward(avrcp_cid);
    }
}

static btstack_data_source_t stdin_source;

static void stdin_readable(btstack_data_source_t *ds, btstack_data_source_callback_type_t type) {
    static char line[256];
    static size_t have;
    char b[256];

    UNUSED(type);
    ssize_t n = read(ds->source.fd, b, sizeof b);
    if (n < 0 && (errno == EINTR || errno == EAGAIN))
        return;
    if (n <= 0) {
        btstack_run_loop_remove_data_source(&stdin_source);
        quit();
        return;
    }
    for (ssize_t i = 0; i < n; i++) {
        if (b[i] == '\n') {
            line[have] = 0;
            have = 0;
            command(line);
        } else if (have < sizeof line - 1) {
            line[have++] = b[i];
        }
    }
}

/* ---- the start ---- */

static void services(void) {
    /* every SBC there is, up to the usual best quality */
    static uint8_t capabilities[] = {0xff, 0xff, 2, 53};
    static uint8_t configuration[4];
    static uint8_t sink_record[150], controller_record[200], target_record[150], id_record[100];

    l2cap_init();
    sdp_init();
    a2dp_sink_init();
    avrcp_init();
    avrcp_controller_init();
    avrcp_target_init();

    a2dp_sink_register_packet_handler(a2dp_event);
    a2dp_sink_register_media_handler(media);
    avdtp_stream_endpoint_t *endpoint = a2dp_sink_create_stream_endpoint(
        AVDTP_AUDIO, AVDTP_CODEC_SBC, capabilities, sizeof capabilities, configuration, sizeof configuration);
    seid = avdtp_local_seid(endpoint);
    avdtp_sink_register_delay_reporting_category(seid);

    avrcp_register_packet_handler(avrcp_event);
    avrcp_controller_register_packet_handler(avrcp_controller_event);
    avrcp_target_register_packet_handler(avrcp_target_event);

    a2dp_sink_create_sdp_record(sink_record, sdp_create_service_record_handle(), AVDTP_SINK_FEATURE_MASK_SPEAKER, NULL,
                                NULL);
    sdp_register_service(sink_record);
    avrcp_controller_create_sdp_record(controller_record, sdp_create_service_record_handle(),
                                       1 << AVRCP_CONTROLLER_SUPPORTED_FEATURE_CATEGORY_PLAYER_OR_RECORDER, NULL, NULL);
    sdp_register_service(controller_record);
    avrcp_target_create_sdp_record(target_record, sdp_create_service_record_handle(),
                                   1 << AVRCP_TARGET_SUPPORTED_FEATURE_CATEGORY_MONITOR_OR_AMPLIFIER, NULL, NULL);
    sdp_register_service(target_record);
    device_id_create_sdp_record(id_record, sdp_create_service_record_handle(), DEVICE_ID_VENDOR_ID_SOURCE_BLUETOOTH,
                                BLUETOOTH_COMPANY_ID_BLUEKITCHEN_GMBH, 1, 1);
    sdp_register_service(id_record);

    gap_set_class_of_device(0x240414); /* audio, rendering: a loudspeaker */
    gap_set_default_link_policy_settings(LM_LINK_POLICY_ENABLE_ROLE_SWITCH | LM_LINK_POLICY_ENABLE_SNIFF_MODE);
    gap_set_allow_role_switch(true);
    gap_ssp_set_io_capability(SSP_IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
    gap_ssp_set_authentication_requirement(SSP_IO_AUTHREQ_MITM_PROTECTION_NOT_REQUIRED_GENERAL_BONDING);
    gap_ssp_set_auto_accept(0);
    gap_set_bondable_mode(0);
    gap_connectable_control(1);
}

/* Adapters with Realtek's RTL8761BU, which needs its firmware at every start (Linux: btusb.c). Others start by
 * themselves. */
static void chip(uint16_t vendor, uint16_t product) {
    static const uint16_t rtl8761bu[][2] = {
        {0x2357, 0x0604}, /* TP-Link UB500 */
        {0x0bda, 0x8771}, {0x0b05, 0x190e}, {0x2550, 0x8761}, {0x6655, 0x8771}, {0x7392, 0xc611}, {0x2b89, 0x8761},
    };

    fprintf(stderr, "btd: adapter %04x:%04x\n", vendor, product);
    for (unsigned i = 0; i < sizeof rtl8761bu / sizeof *rtl8761bu; i++) {
        if (rtl8761bu[i][0] != vendor || rtl8761bu[i][1] != product)
            continue;
        btstack_chipset_realtek_set_firmware_folder_path(opt.firmware);
        btstack_chipset_realtek_set_config_folder_path(opt.firmware);
        btstack_chipset_realtek_set_product_id(0x8771);
        hci_set_chipset(btstack_chipset_realtek_instance());
        hci_enable_custom_pre_init();
    }
}

static int hci_open(const char *path) {
    struct sockaddr_un a = {.sun_family = AF_UNIX};

    if (!strncmp(path, "tcp:", 4)) {
        struct sockaddr_in in = {.sin_family = AF_INET};
        char host[32] = "";
        unsigned port = 0;
        int one = 1;

        if (sscanf(path + 4, "%31[0-9.]:%u", host, &port) != 2 || !inet_aton(host, &in.sin_addr))
            return -1;
        in.sin_port = htons((uint16_t)port);
        int t = socket(AF_INET, SOCK_STREAM, 0);
        setsockopt(t, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
        return t >= 0 && !connect(t, (struct sockaddr *)&in, sizeof in) ? t : -1;
    }
    if (strncmp(path, "unix:", 5))
        return open(path, O_RDWR);
    snprintf(a.sun_path, sizeof a.sun_path, "%s", path + 5);
    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    return s >= 0 && !connect(s, (struct sockaddr *)&a, sizeof a) ? s : -1;
}

int main(int argc, char **argv) {
    static const struct option options[] = {
        {"hci", 1, 0, 'h'}, {"store", 1, 0, 's'}, {"firmware", 1, 0, 'f'}, {"name", 1, 0, 'n'}, {"log", 1, 0, 'l'},
        {"usb", 1, 0, 'u'}, {0, 0, 0, 0},
    };
    const char *hci = NULL, *log = NULL;
    unsigned id[2] = {0, 0};
    int c;

    snprintf(opt.name, sizeof opt.name, "Denon Cocoon");
    while ((c = getopt_long(argc, argv, "", options, NULL)) != -1) {
        switch (c) {
        case 'h':
            hci = optarg;
            break;
        case 's':
            opt.store = optarg;
            break;
        case 'f':
            opt.firmware = optarg;
            break;
        case 'n':
            snprintf(opt.name, sizeof opt.name, "%s", optarg);
            break;
        case 'l':
            log = optarg;
            break;
        case 'u': /* VENDOR:PRODUCT, for a socket (the test) */
            sscanf(optarg, "%x:%x", &id[0], &id[1]);
            break;
        default:
            return 2;
        }
    }
    if (!hci || !opt.store) {
        fprintf(stderr, "usage: btd --hci PATH --store FILE [--firmware DIR] [--name NAME] [--log FILE]\n");
        return 2;
    }
    signal(SIGPIPE, SIG_IGN);
    opt.hci = hci_open(hci);
    if (opt.hci < 0) {
        fprintf(stderr, "btd: %s: %s\n", hci, strerror(errno));
        return 3;
    }
#ifdef __linux__
    __u16 usb[2];
    if (!ioctl(opt.hci, BTHCI_ID, usb)) {
        id[0] = usb[0];
        id[1] = usb[1];
    }
#endif
    /* what BTstack prints goes to the log, not between the samples */
    int out = dup(1);
    dup2(2, 1);
    setvbuf(stdout, NULL, _IOLBF, 0);

    btstack_memory_init();
    btstack_run_loop_init(btstack_run_loop_posix_get_instance());
    if (log && !hci_dump_posix_fs_open(log, HCI_DUMP_BTSNOOP))
        hci_dump_init(hci_dump_posix_fs_get_instance());
    tlv = btstack_tlv_posix_init_instance(&tlv_context, opt.store);
    btstack_tlv_set_instance(tlv, &tlv_context);

    hci_init(&transport, NULL);
    hci_set_link_key_db(btstack_link_key_db_tlv_get_instance(tlv, &tlv_context));
    chip((uint16_t)id[0], (uint16_t)id[1]);
    hci_callback.callback = hci_event;
    hci_add_event_handler(&hci_callback);
    services();
    gap_set_local_name(opt.name);

    btstack_run_loop_set_data_source_fd(&stdin_source, 0);
    btstack_run_loop_set_data_source_handler(&stdin_source, stdin_readable);
    btstack_run_loop_enable_data_source_callbacks(&stdin_source, DATA_SOURCE_CALLBACK_READ);
    btstack_run_loop_add_data_source(&stdin_source);

    report_fd = out;
    hci_power_control(HCI_POWER_ON);
    btstack_run_loop_execute();
    return 0;
}
