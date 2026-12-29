# btd (btd.c) on BTstack: BTSTACK = its source tree. `make BTSTACK=... CC=...`; LOG=1: with BTstack's log
BTSTACK ?= btstack
OUT ?= .
here := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))

src := $(here)btd.c \
  $(addprefix $(BTSTACK)/src/, ad_parser.c btstack_audio.c btstack_crypto.c btstack_linked_list.c btstack_memory.c \
    btstack_memory_pool.c btstack_run_loop.c btstack_tlv.c btstack_util.c hci.c hci_cmd.c hci_dump.c hci_event.c \
    l2cap.c l2cap_signaling.c btstack_ltv_builder.c) \
  $(addprefix $(BTSTACK)/src/classic/, a2dp.c a2dp_sink.c avdtp.c avdtp_acceptor.c avdtp_initiator.c avdtp_sink.c \
    avdtp_util.c avrcp.c avrcp_controller.c avrcp_target.c btstack_link_key_db_tlv.c btstack_sbc_decoder_bluedroid.c \
    btstack_sbc_plc.c btstack_sbc_bluedroid.c device_id_server.c sdp_client.c sdp_server.c sdp_util.c) \
  $(addprefix $(BTSTACK)/platform/posix/, btstack_run_loop_posix.c btstack_tlv_posix.c hci_dump_posix_fs.c) \
  $(BTSTACK)/chipset/realtek/btstack_chipset_realtek.c \
  $(addprefix $(BTSTACK)/3rd-party/bluedroid/decoder/srce/, alloc.c bitalloc.c bitalloc-sbc.c bitstream-decode.c \
    decoder-oina.c decoder-private.c decoder-sbc.c dequant.c framing.c framing-sbc.c oi_codec_version.c \
    synthesis-sbc.c synthesis-dct8.c synthesis-8-generated.c)

flags := -std=gnu11 -O2 -ffunction-sections -fdata-sections -Wall -Wextra -D_POSIX_MONOTONIC_CLOCK=200809 \
  $(if $(LOG),-DBTD_LOG) -I$(here) -I$(here)../bthci -I$(BTSTACK)/src -I$(BTSTACK)/src/classic -I$(BTSTACK)/platform/posix \
  -I$(BTSTACK)/chipset/realtek $(addprefix -I$(BTSTACK)/3rd-party/bluedroid/,decoder/include encoder/include)
gc := $(if $(filter Darwin,$(shell uname)),-dead_strip,-Wl,--gc-sections)

obj := $(patsubst %.c,$(OUT)/obj/%.o,$(notdir $(src)))
vpath %.c $(sort $(dir $(src)))

$(OUT)/btd: $(obj)
	$(CC) $(LDFLAGS) $(gc) -o $@ $^
$(OUT)/obj/btd.o: flags += -Werror -Wno-unused-command-line-argument
$(OUT)/obj/%.o: %.c $(here)btstack_config.h
	@mkdir -p $(@D)
	$(CC) $(flags) $(CFLAGS) -c -o $@ $<
