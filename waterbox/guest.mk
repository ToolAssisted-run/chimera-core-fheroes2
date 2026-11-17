# guest.mk - core.wbx: the same SDL, zlib, game and core sources as native.mk,
# built with miniBox's musl/libstdc++ guest toolchain (the game is C++) and
# linked at the guest base. Objects land in build/guest; core.wbx is checked by
# miniBox's check-wbx.sh (no thread-local storage without a segment, no red
# zone) before it counts as built.
#
# Needs miniBox built WITH the C++ guest toolchain:
#   meson setup <miniBox>/build/meson-cpp <miniBox> -Dguest_cpp=true && ninja -C <miniBox>/build/meson-cpp
#
# Usage: make -f guest.mk -j$(nproc) [MB=<miniBox checkout>]

.DEFAULT_GOAL := all
include sources.mk

B      := $(ROOT)/build/guest
MBUILD := $(MB)/build/meson-cpp
SR     := $(MBUILD)/guest-sysroot
GCCVER := $(shell gcc -dumpfullversion)
# the system's compilers over the guest sysroot, through its specs (musl's
# headers and start files, -mno-red-zone)
CC     := gcc -specs $(SR)/lib/musl-gcc.specs
CXX    := g++ -specs $(SR)/lib/musl-gcc.specs

# BizHawk waterbox's frozen guest flags, as miniBox's source/guest/meson.build
# gives them to a guest. Built for the CPU this runs on, with miniBox's own
# flags for that CPU (waterbox_cpu_flags).
ARCH := $(shell uname -m)
ifeq ($(ARCH),aarch64)
CPUFLAGS := -mbranch-protection=none -mno-outline-atomics -ffp-contract=off -fsigned-char -ffixed-x18
else
CPUFLAGS := -mcmodel=large -mno-red-zone -fcf-protection=none
endif
WBFLAGS := -fvisibility=hidden $(CPUFLAGS) -mstack-protector-guard=global \
	-fno-stack-protector -fno-pic -fno-pie -DNDEBUG -DCHIMERA_GUEST
MBINCS := -I$(MB)/extern/emulibc -I$(MB)/source/guest/include -I$(MB)/extern/jsmn
CXXINCS := -I$(SR)/include/c++/$(GCCVER) -I$(SR)/include/c++/$(GCCVER)/$(ARCH)-linux-musl

SDL_CFLAGS := $(WBFLAGS) $(SDL_CFLAGS_COMMON) $(SDL_WARN)
ZLIB_CFLAGS := $(WBFLAGS) $(ZLIB_CFLAGS_COMMON)
SMK_CFLAGS := $(WBFLAGS) $(SMK_CFLAGS_COMMON)
FH_CXXFLAGS := $(WBFLAGS) $(FH_CXXFLAGS_COMMON) $(CXXINCS) -fexceptions -w
CORE_CFLAGS := $(WBFLAGS) $(CORE_CFLAGS_COMMON) $(MBINCS) -I. -Wall
CORE_CXXFLAGS := $(WBFLAGS) $(CORE_CXXFLAGS_COMMON) $(CXXINCS) $(MBINCS) -I. -fexceptions -Wall -Wno-unused-function

$(call flags_stamp,$(B),$(CC) | $(CXX) | $(SDL_CFLAGS) | $(ZLIB_CFLAGS) | $(SMK_CFLAGS) | $(FH_CXXFLAGS) | $(FH_MAIN) | $(CORE_CFLAGS) | $(CORE_CXXFLAGS))

SDL_OBJS := $(patsubst $(SDL)/%.c,$(B)/sdl/%.o,$(SDL_SRCS))
ZLIB_OBJS := $(patsubst $(ZLIB)/%.c,$(B)/zlib/%.o,$(ZLIB_SRCS))
SMK_OBJS := $(patsubst $(FH)/%.c,$(B)/fh/%.o,$(SMK_SRCS))
FH_OBJS := $(patsubst $(FH)/%.cpp,$(B)/fh/%.o,$(FH_SRCS))
CORE_OBJS := $(addprefix $(B)/core/,$(addsuffix .o,$(CORE_C_NAMES) $(CORE_CXX_NAMES))) $(B)/core/coroutine.o $(B)/core/h2d-data.o $(B)/core/h2sf-data.o

all: $(B)/core.wbx

$(SR)/lib/libstdc++.a:
	@echo "miniBox's C++ guest toolchain is missing: $(SR)" >&2
	@echo "build it: meson setup $(MBUILD) $(MB) -Dguest_cpp=true && ninja -C $(MBUILD)" >&2
	@false

$(B)/sdl/%.o: $(SDL)/%.c $(INC_DIR)/SDL2/.stamp $(B)/flags | $(SR)/lib/libstdc++.a
	@mkdir -p $(dir $@)
	$(CC) $(SDL_CFLAGS) -c -o $@ $<

# SDL's audio converters on x86-64 are the SSE2 ones, which it chooses by asking
# the CPU (disabled here); without SSE2 declared for this one file it builds and
# chooses the C ones (sources.mk)
$(B)/sdl/src/audio/SDL_audiotypecvt.o: $(SDL)/src/audio/SDL_audiotypecvt.c $(INC_DIR)/SDL2/.stamp $(B)/flags | $(SR)/lib/libstdc++.a
	@mkdir -p $(dir $@)
	$(CC) $(SDL_CFLAGS) -U__SSE2__ -c -o $@ $<

$(B)/zlib/%.o: $(ZLIB)/%.c $(B)/flags | $(SR)/lib/libstdc++.a
	@mkdir -p $(dir $@)
	$(CC) $(ZLIB_CFLAGS) -c -o $@ $<

$(B)/fh/%.o: $(FH)/%.c $(PATCH_STAMP) $(B)/flags | $(SR)/lib/libstdc++.a
	@mkdir -p $(dir $@)
	$(CC) $(SMK_CFLAGS) -c -o $@ $<

$(B)/fh/%.o: $(FH)/%.cpp $(PATCH_STAMP) $(INC_DIR)/SDL2/.stamp $(B)/flags | $(SR)/lib/libstdc++.a
	@mkdir -p $(dir $@)
	$(CXX) $(FH_CXXFLAGS) $(if $(filter %/game/fheroes2.cpp,$<),$(FH_MAIN)) -c -o $@ $<

$(B)/core/%.o: %.c $(CORE_HDRS) $(PATCH_STAMP) $(INC_DIR)/SDL2/.stamp $(B)/flags | $(SR)/lib/libstdc++.a
	@mkdir -p $(dir $@)
	$(CC) $(CORE_CFLAGS) -c -o $@ $<

$(B)/core/%.o: %.cpp $(CORE_HDRS) $(PATCH_STAMP) $(INC_DIR)/SDL2/.stamp $(B)/flags | $(SR)/lib/libstdc++.a
	@mkdir -p $(dir $@)
	$(CXX) $(CORE_CXXFLAGS) -c -o $@ $<

# the guest kit's link recipe (the DOSBox-X and Retro Engine cores'): the large
# code model's --no-relax, the weak pthread pulls libgcc_eh needs, cxxglue for
# the unwinder
$(B)/core.wbx: $(CORE_OBJS) $(FH_OBJS) $(SMK_OBJS) $(ZLIB_OBJS) $(SDL_OBJS)
	$(CXX) -static -no-pie -Wl,--eh-frame-hdr -Wl,-O2 -Wl,--no-relax -Wl,--strip-debug -Wl,-z,stack-size=8388608 \
		-T $(MB)/source/guest/linkscript.T \
		-Wl,-u,pthread_once -Wl,-u,pthread_cond_wait -Wl,-u,pthread_cond_broadcast -Wl,-u,pthread_key_create \
		-o $@.tmp $^ $(MBUILD)/source/guest/cxxglue.c.o $(MBUILD)/source/guest/emulibc.c.o $(WRAP_FLAGS) \
		-L$(SR)/lib -lstdc++ -lm -lgcc -lgcc_eh -lc
	# an aarch64 guest reads its thread pointer from the machine's slot
	if [ $(ARCH) = aarch64 ]; then python3 $(MB)/source/guest/wbx-tp-rewrite.py $@.tmp; fi
	sh $(MB)/source/guest/check-wbx.sh $@.tmp
	mv $@.tmp $@

# the game's own pictures, built into the core (embed.py)
$(B)/core/h2d-data.o: $(H2D_C) $(B)/flags
	@mkdir -p $(dir $@)
	$(CC) $(CORE_CFLAGS) -c -o $@ $<

$(B)/core/h2sf-data.o: $(H2SF_C) $(B)/flags
	@mkdir -p $(dir $@)
	$(CC) $(CORE_CFLAGS) -c -o $@ $<

clean:
	rm -rf $(B)

.PHONY: all clean
