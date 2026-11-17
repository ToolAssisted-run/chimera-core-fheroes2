# sources.mk - what native.mk and guest.mk both build: the same files with the
# same defines, so the native reference and the sandboxed core are the same
# program. Included, not run.

ROOT   := ..
FH     := $(ROOT)/extern/fheroes2/src
SDL    := $(ROOT)/extern/SDL
ZLIB   := $(ROOT)/extern/zlib
MB     ?= $(or $(MINIBOX_DIR),$(HOME)/chimera/extern/chimera-common-minibox)
INC_DIR := $(ROOT)/build/include

# ---- SDL 2 (the submodule extern/SDL, tag release-2.32.10), built the way its
# own Makefile.minimal builds it (the SDLPoP and Retro Engine cores' recipe):
# the platform-neutral configuration - dummy video and audio drivers, no
# threads, no timers, no joysticks, no dynamic loading - and the portable C of
# every subsystem, with the software renderer. On top:
#   SDL_CPUINFO_DISABLED  SDL asks the CPU nothing, so every blitter is the C
#                         one on every host
#   NEED_SCALAR_CONVERTER_FALLBACKS
#                         SDL's audio converters: on x86-64 it builds only the
#                         SSE2 ones and chooses them by asking the CPU, which
#                         it may not now; this builds the C ones (the sound
#                         effects' conversion to the device's format)
#   DYNAPI_NEEDS_DLOPEN   (without HAVE_DLOPEN) no dynamic API, which would let
#                         an environment variable load another SDL
#   HAVE_MALLOC, HAVE_STDIO_H
#                         SDL allocates and opens files with the C library
SDL_DIRS := src src/atomic src/audio src/audio/dummy src/cpuinfo src/events src/file \
	src/haptic src/haptic/dummy src/hidapi src/joystick src/joystick/dummy src/loadso/dummy \
	src/power src/filesystem/dummy src/locale src/locale/dummy src/misc src/misc/dummy \
	src/render src/render/software src/sensor src/sensor/dummy src/stdlib src/libm \
	src/thread src/thread/generic src/timer src/timer/dummy src/video src/video/yuv2rgb \
	src/video/dummy
SDL_WARN := -w -Wno-error=incompatible-pointer-types
SDL_SRCS := $(sort $(foreach d,$(SDL_DIRS),$(wildcard $(SDL)/$(d)/*.c)))
SDL_DEFS := -DSDL_CPUINFO_DISABLED=1 -DNEED_SCALAR_CONVERTER_FALLBACKS=1 -DDYNAPI_NEEDS_DLOPEN=1 -DHAVE_MALLOC=1 -DHAVE_STDLIB_H=1 -DHAVE_STDIO_H=1 -DHAVE_STRING_H=1

# the transcendental functions, which detmath.c answers in both builds (the
# game's and the libraries'): not builtins, so the compiler neither folds them
# nor fuses a sin and a cos
MATH_FUNCS := sin cos tan acos atan atan2 exp log pow exp2 log2 log10 sinf cosf tanf acosf asinf atanf atan2f \
	expf logf powf exp2f log2f log10f
NO_BUILTIN_MATH := $(foreach f,$(MATH_FUNCS) sincos sincosf,-fno-builtin-$(f))

# ---- zlib (v1.3.2): the game's compressed data and saved games
ZLIB_NAMES := adler32 compress crc32 deflate gzclose gzlib gzread gzwrite infback inffast inflate \
	inftrees trees uncompr zutil
ZLIB_SRCS := $(addprefix $(ZLIB)/,$(addsuffix .c,$(ZLIB_NAMES)))
ZLIB_DEFS := -DHAVE_UNISTD_H

# ---- the game: every file of fheroes2's engine/ and fheroes2/ as its
# CMakeLists.txt takes them (the map editor is part of the game), and libsmacker
# for the videos. The game's own main() is renamed: the core is the way in.
FH_SRCS := $(sort $(wildcard $(FH)/engine/*.cpp) $(shell find $(FH)/fheroes2 -name '*.cpp'))
SMK_SRCS := $(FH)/thirdparty/libsmacker/smacker.c
FH_INCS := -I$(FH)/engine $(addprefix -I$(FH)/fheroes2/,agg ai army audio battle campaign castle dialog editor game gui h2d \
	heroes image kingdom maps monster resource spell system world) -I$(FH)/thirdparty/libsmacker
# As upstream's CMake and Makefile configure it, with:
#   CHIMERA_CORE     the patches' own code (the machine's clock, files, random
#                    numbers, one thread)
#   FHEROES2_DATA    where the game looks for its data in the machine: its root
#                    folder (vfs.cpp)
FH_DEFS := -DCHIMERA_CORE=1 -DFHEROES2_DATA=/h2 -DNDEBUG
FH_MAIN := -Dmain=fheroes2_main
FH_CXXFLAGS_COMMON := -std=gnu++17 -O2 $(NO_BUILTIN_MATH) $(FH_DEFS) -Icompat -I$(INC_DIR) -I$(SDL)/include -I$(ZLIB) $(FH_INCS)
SMK_CFLAGS_COMMON := -std=gnu11 -O2 -w -I$(FH)/thirdparty/libsmacker $(NO_BUILTIN_MATH)

# ---- the core
CORE_C_NAMES := seams mixer music detmath wbx-entry h2-settings
CORE_CXX_NAMES := h2-driver vfs game-state
CORE_HDRS := h2-driver.h vfs.h compat/SDL_mixer.h
CORE_CFLAGS_COMMON := -std=gnu11 -O2 -Icompat -I$(INC_DIR) -I$(SDL)/include $(NO_BUILTIN_MATH)
CORE_CXXFLAGS_COMMON := $(FH_CXXFLAGS_COMMON)

# ---- the calls the core answers itself
WRAPS := fopen time localtime localtime_r SDL_GetPerformanceCounter SDL_GetPerformanceFrequency \
	SDL_GetTicks SDL_GetTicks64 SDL_Delay SDL_Init SDL_InitSubSystem SDL_OpenAudioDevice SDL_OpenAudio \
	SDL_PauseAudioDevice SDL_PauseAudio SDL_CloseAudioDevice SDL_CloseAudio SDL_LockAudio SDL_UnlockAudio \
	SDL_LockAudioDevice SDL_UnlockAudioDevice SDL_CreateThread SDL_CreateRenderer SDL_RenderPresent SDL_DestroyRenderer \
	SDL_PollEvent SDL_GetModState SDL_GetNumDisplayModes SDL_GetDisplayMode SDL_GetCurrentDisplayMode SDL_GetDesktopDisplayMode SDL_GetDisplayBounds getenv \
	$(MATH_FUNCS)
WRAP_FLAGS := $(foreach w,$(WRAPS),-Wl,--wrap=$(w))

# the game's own pictures, as a C file
H2D_C := $(ROOT)/build/h2d-data.c
$(H2D_C): $(ROOT)/extern/fheroes2/files/data/resurrection.h2d embed.py
	@mkdir -p $(dir $@)
	python3 embed.py $< $@ h2_resurrection_h2d

# the game's SoundFont (fheroes2's own, a trimmed GeneralUser GS), as a C file
H2SF_C := $(ROOT)/build/h2sf-data.c
$(H2SF_C): $(ROOT)/extern/fheroes2/files/soundfonts/fheroes2.sf3 embed.py
	@mkdir -p $(dir $@)
	python3 embed.py $< $@ h2_soundfont_sf3

# the patch series goes onto the submodule before anything of the game builds
PATCH_STAMP := $(ROOT)/build/patches.stamp
$(PATCH_STAMP): $(wildcard $(ROOT)/patches/*.patch) apply-patches.sh
	sh apply-patches.sh
	@mkdir -p $(dir $@)
	@touch $@

# The game includes SDL's headers by their own names (<SDL_events.h>), and
# <SDL2/SDL.h> is asked for by some: a directory (INC_DIR) that has them both
SDL_HDRS := $(wildcard $(SDL)/include/*.h)
$(INC_DIR)/SDL2/.stamp: $(SDL_HDRS)
	@mkdir -p $(INC_DIR)/SDL2
	cp $(SDL_HDRS) $(INC_DIR)/SDL2/
	@touch $@

SDL_CFLAGS_COMMON := -O2 -fno-strict-aliasing $(SDL_DEFS) -I$(SDL)/include
ZLIB_CFLAGS_COMMON := -std=gnu11 -O2 -w $(ZLIB_DEFS) -I$(ZLIB)

# Every object depends on the flags it was built with: a change to them
# rebuilds it.
define flags_stamp
$(shell mkdir -p $(1); printf '%s\n' '$(2)' | cmp -s - $(1)/flags || printf '%s\n' '$(2)' > $(1)/flags)
endef
