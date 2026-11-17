# native.mk - the native reference: the same SDL, zlib, game and core sources
# as guest.mk, built for this computer, plus the two harnesses (run-native
# drives the core's calls directly; run-wbx drives core.wbx through the miniBox
# host exactly as Chimera does). Objects land in build/native.
#
# Usage: make -f native.mk -j$(nproc) [MB=<miniBox checkout>]

.DEFAULT_GOAL := all
include sources.mk

B := $(ROOT)/build/native
MBINCS := -Inative-shim -I$(MB)/source/guest/include -I$(MB)/extern/jsmn

SDL_CFLAGS := $(SDL_CFLAGS_COMMON) $(SDL_WARN)
ZLIB_CFLAGS := $(ZLIB_CFLAGS_COMMON)
SMK_CFLAGS := $(SMK_CFLAGS_COMMON)
FH_CXXFLAGS := $(FH_CXXFLAGS_COMMON) -w
CORE_CFLAGS := $(CORE_CFLAGS_COMMON) $(MBINCS) -I. -Wall
CORE_CXXFLAGS := $(CORE_CXXFLAGS_COMMON) $(MBINCS) -I. -Wall -Wno-unused-function

$(call flags_stamp,$(B),$(SDL_CFLAGS) | $(ZLIB_CFLAGS) | $(SMK_CFLAGS) | $(FH_CXXFLAGS) | $(FH_MAIN) | $(CORE_CFLAGS) | $(CORE_CXXFLAGS))

SDL_OBJS := $(patsubst $(SDL)/%.c,$(B)/sdl/%.o,$(SDL_SRCS))
ZLIB_OBJS := $(patsubst $(ZLIB)/%.c,$(B)/zlib/%.o,$(ZLIB_SRCS))
SMK_OBJS := $(patsubst $(FH)/%.c,$(B)/fh/%.o,$(SMK_SRCS))
FH_OBJS := $(patsubst $(FH)/%.cpp,$(B)/fh/%.o,$(FH_SRCS))
CORE_OBJS := $(addprefix $(B)/core/,$(addsuffix .o,$(CORE_C_NAMES) $(CORE_CXX_NAMES))) $(B)/core/coroutine.o $(B)/core/h2d-data.o $(B)/core/h2sf-data.o

all: $(B)/run-native $(B)/run-wbx

$(B)/sdl/%.o: $(SDL)/%.c $(INC_DIR)/SDL2/.stamp $(B)/flags
	@mkdir -p $(dir $@)
	gcc $(SDL_CFLAGS) -c -o $@ $<

# SDL's audio converters on x86-64 are the SSE2 ones, which it chooses by asking
# the CPU (disabled here); without SSE2 declared for this one file it builds and
# chooses the C ones (sources.mk)
$(B)/sdl/src/audio/SDL_audiotypecvt.o: $(SDL)/src/audio/SDL_audiotypecvt.c $(INC_DIR)/SDL2/.stamp $(B)/flags
	@mkdir -p $(dir $@)
	gcc $(SDL_CFLAGS) -U__SSE2__ -c -o $@ $<

$(B)/zlib/%.o: $(ZLIB)/%.c $(B)/flags
	@mkdir -p $(dir $@)
	gcc $(ZLIB_CFLAGS) -c -o $@ $<

$(B)/fh/%.o: $(FH)/%.c $(PATCH_STAMP) $(B)/flags
	@mkdir -p $(dir $@)
	gcc $(SMK_CFLAGS) -c -o $@ $<

$(B)/fh/%.o: $(FH)/%.cpp $(PATCH_STAMP) $(INC_DIR)/SDL2/.stamp $(B)/flags
	@mkdir -p $(dir $@)
	g++ $(FH_CXXFLAGS) $(if $(filter %/game/fheroes2.cpp,$<),$(FH_MAIN)) -c -o $@ $<

$(B)/core/%.o: %.c $(CORE_HDRS) $(PATCH_STAMP) $(INC_DIR)/SDL2/.stamp $(B)/flags
	@mkdir -p $(dir $@)
	gcc $(CORE_CFLAGS) -c -o $@ $<

$(B)/core/%.o: %.cpp $(CORE_HDRS) $(PATCH_STAMP) $(INC_DIR)/SDL2/.stamp $(B)/flags
	@mkdir -p $(dir $@)
	g++ $(CORE_CXXFLAGS) -c -o $@ $<

$(B)/core/run-native.o: run-native.c gate-harness.h h2-driver.h $(B)/flags
	@mkdir -p $(dir $@)
	gcc -O2 -Wall -DGATE_NATIVE -I. -c -o $@ $<

$(B)/run-native: $(CORE_OBJS) $(FH_OBJS) $(SMK_OBJS) $(ZLIB_OBJS) $(SDL_OBJS) $(B)/core/run-native.o
	g++ -no-pie -o $@ $^ $(WRAP_FLAGS) -lm

# run-wbx links the miniBox host library
MBHOST := $(MB)/build/meson-linux/source/host
$(B)/run-wbx: run-wbx.c gate-harness.h h2-driver.h $(B)/flags
	gcc -O2 -Wall -I. -I$(MB)/source/host -o $@ run-wbx.c $(MBHOST)/libminiboxhost.so -Wl,-rpath,$(MBHOST)

# the game's own pictures, built into the core (embed.py)
$(B)/core/h2d-data.o: $(H2D_C) $(B)/flags
	@mkdir -p $(dir $@)
	gcc $(CORE_CFLAGS) -c -o $@ $<

$(B)/core/h2sf-data.o: $(H2SF_C) $(B)/flags
	@mkdir -p $(dir $@)
	gcc $(CORE_CFLAGS) -c -o $@ $<

clean:
	rm -rf $(B)

.PHONY: all clean
