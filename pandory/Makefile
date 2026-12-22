# Moonlight Embedded for the Pandora DX (Pandory): single static-ish binary, SDL2 + GLES2 renderer, software H.264.
# usage: make -C pandory SDK=/path/to/pandorydx-toolchain SDL_INC=/path/to/SDL-2.0.7/include DEPS=/path/to/deps-prefix
SDK     ?= /home/claude/pdx
SDL_INC ?= /home/claude/sdl207/include
DEPS    ?= /home/claude/build/prefix
TC      ?= $(SDK)/existing_toolchain_gcc_6.3.1_linaro
CC      := $(TC)/bin/arm-linux-gnueabihf-gcc
STRIP   := $(TC)/bin/arm-linux-gnueabihf-strip
LIBS    := $(SDK)/libraries_from_pandoradx
TOP     := $(abspath ..)
OUT     ?= $(TOP)/build-pandory
DEPWORK ?= $(abspath $(DEPS)/..)
MC      := $(TOP)/third_party/moonlight-common-c

ARCH    := -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard
CFLAGS  := $(ARCH) -O3 -std=gnu11 -fPIC -w -DNDEBUG -DPANDORY -DHAVE_SDL -DHAVE_GETAUXVAL -D_GNU_SOURCE \
           -DHAS_SOCKLEN_T -DHAVE_CLOCK_GETTIME -DHAVE_CLOCK_MONOTONIC \
           -I$(OUT) -I$(TOP)/src -I$(TOP)/libgamestream -I$(MC)/src -I$(MC)/enet/include \
           -I$(MC)/nanors -I$(MC)/nanors/deps -I$(MC)/nanors/deps/obl -I$(TOP)/third_party/h264bitstream \
           -I$(TOP)/pandory/compat/include -I$(DEPS)/include -I$(DEPS)/include/opus -I$(SDL_INC)

GS_SRC  := $(addprefix $(TOP)/libgamestream/,client.c discover.c http.c mkcert.c sps.c xml.c) \
           $(wildcard $(TOP)/third_party/h264bitstream/*.c)
MC_SRC  := $(wildcard $(MC)/src/*.c) $(filter-out %win32.c,$(wildcard $(MC)/enet/*.c)) \
           $(MC)/nanors/rs.c $(MC)/nanors/deps/obl/oblas_common.c $(MC)/nanors/deps/obl/oblas_lite.c
ML_SRC  := $(wildcard $(TOP)/src/*.c) $(addprefix $(TOP)/src/input/,sdl.c mapping.c noevdev.c) \
           $(addprefix $(TOP)/src/video/,ffmpeg.c sdl.c) $(TOP)/src/audio/sdl.c
SRC     := $(GS_SRC) $(MC_SRC) $(ML_SRC)
OBJ     := $(patsubst $(TOP)/%.c,$(OUT)/obj/%.o,$(SRC))

LDLIBS  := $(DEPS)/lib/libavcodec.a $(DEPS)/lib/libavutil.a $(DEPS)/lib/libopus.a \
           $(DEPS)/lib/libcurl.a $(DEPS)/lib/libssl.a $(DEPS)/lib/libcrypto.a \
           $(LIBS)/libSDL2-2.0.so.0 $(LIBS)/libexpat.so.1 $(LIBS)/libuuid.so.1 $(LIBS)/libz.so.1 \
           -lm -lpthread -ldl

all: $(OUT)/moonlight

$(OUT)/configuration.h:
	mkdir -p $(OUT)
	printf '#define VERSION_MAJOR 2\n#define VERSION_MINOR 7\n#define VERSION_PATCH 1\n#define COMPILE_OPTIONS "SDL PANDORY"\n' > $@

$(OUT)/obj/%.o: $(TOP)/%.c $(OUT)/configuration.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/moonlight: $(OBJ)
	$(CC) $(ARCH) -o $@ $(OBJ) $(LDLIBS) -Wl,-rpath-link,$(LIBS) -Wl,--allow-shlib-undefined -Wl,--gc-sections -s
	# GCC 6 has no -ffile-prefix-map: blank the build-machine paths that __FILE__ / OPENSSLDIR leave in the binary (same length)
	SCRUB="$(TOP)/ $(DEPS)/ $(SDK)/ $(DEPWORK)/ $(EXTRA_SCRUB)" perl -pi -e 's#/tmp/%sXXXXXX#./tmp%sXXXXXX#g; BEGIN{@p=sort{length($$b)<=>length($$a)}grep{length}split(" ",$$ENV{SCRUB})} for $$x(@p){$$q=quotemeta($$x); s/$$q/"."x length($$x)/ge}' $@

clean:
	rm -rf $(OUT)
