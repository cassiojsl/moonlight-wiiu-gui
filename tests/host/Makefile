# Host tests for the platform independent code. Run with: make -C tests/host
ROOT    := ../..
CC      := gcc
PKGS    := freetype2 libpng
CFLAGS  := -std=gnu11 -g -O1 -Wall -Wextra -Wno-unused-parameter -Werror \
           -fsanitize=address,undefined -fno-sanitize-recover=all \
           -I$(ROOT)/src -I$(ROOT)/src/ui -I$(ROOT)/src/wiiu -I. \
           -isystem $(ROOT)/third_party/moonlight-common-c/src $(shell pkg-config --cflags $(PKGS))
LDLIBS  := $(shell pkg-config --libs $(PKGS)) -lexpat -lz -lm

TESTS   := test_conf test_frame_buffers test_canvas test_app test_settings render_screens test_job_queue test_xml test_input test_net_scan test_stats

test_conf_SRC := $(ROOT)/src/conf_store.c
test_frame_buffers_SRC := $(ROOT)/src/wiiu/frame_buffers.c
APP_SRC := fake_backend.c $(ROOT)/src/conf_store.c $(ROOT)/src/ui/ui_app.c $(ROOT)/src/ui/ui_settings.c $(ROOT)/src/ui/ui_strings.c $(ROOT)/src/ui/ui_image.c
test_app_SRC := $(APP_SRC)
test_settings_SRC := $(APP_SRC)
render_screens_SRC := $(APP_SRC) $(ROOT)/src/ui/ui_screens.c $(ROOT)/src/ui/ui_canvas.c
test_job_queue_SRC := $(ROOT)/src/wiiu/job_queue.c
test_net_scan_SRC := $(ROOT)/src/wiiu/net_scan.c
test_input_SRC := $(ROOT)/src/wiiu/input_logic.c
test_stats_SRC := $(ROOT)/src/wiiu/stream_stats.c
test_xml_SRC := $(ROOT)/libgamestream/xml.c $(ROOT)/libgamestream/set_error.c
test_canvas_SRC := $(ROOT)/src/ui/ui_canvas.c $(ROOT)/src/ui/ui_image.c

.PHONY: all
all: $(TESTS:%=run-%)

run-%: out/%
	./$<

HEADERS := $(wildcard *.h $(ROOT)/src/*.h $(ROOT)/src/*/*.h $(ROOT)/src/ui/lang/*.h)

.SECONDARY:
.SECONDEXPANSION:
out/render_screens: LDLIBS += -Wl,--wrap=ui_text -Wl,--wrap=ui_text_wrap
out/%: %.c $$($$*_SRC) $(HEADERS) Makefile
	@mkdir -p out
	$(CC) $(CFLAGS) -o $@ $< $($*_SRC) $(LDLIBS)
