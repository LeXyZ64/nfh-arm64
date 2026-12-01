# Neighbours from Hell - SDL2 port (Linux / aarch64 handhelds)
#
#   make                      native build (uses sdl2-config + pkg-config)
#   make CROSS=aarch64-linux-gnu-   cross compile (needs arm64 SDL2/FreeType dev files; see below)
#   make clean
#
# The recommended way to build for a handheld is tools/docker_build.sh, which builds
# natively inside an arm64 Ubuntu 20.04 container (glibc 2.31 => also runs on ArkOS)
# and collects the shared libraries the port must ship.

TARGET   ?= nfh.aarch64
CROSS    ?=
CC       := $(CROSS)gcc
PKGCONF  ?= $(CROSS)pkg-config
BUILD    ?= build

SDL_CFLAGS ?= $(shell sdl2-config --cflags 2>/dev/null || $(PKGCONF) --cflags sdl2)
SDL_LIBS   ?= $(shell sdl2-config --libs 2>/dev/null || $(PKGCONF) --libs sdl2) -lSDL2_image -lSDL2_mixer
FT_CFLAGS  ?= $(shell $(PKGCONF) --cflags freetype2 2>/dev/null)
FT_LIBS    ?= $(shell $(PKGCONF) --libs freetype2 2>/dev/null || echo -lfreetype)

# Extra objects/flags hook (used for headless test builds).
EXTRA_SRCS   ?=
EXTRA_CFLAGS ?=
EXTRA_LIBS   ?=

OPT      ?= -O2
CFLAGS   += -std=gnu2x $(OPT) -g -Wall -Wno-trigraphs -Wno-unused-result \
            -Isrc $(SDL_CFLAGS) $(FT_CFLAGS) $(EXTRA_CFLAGS) -ffunction-sections -fdata-sections
LDFLAGS  += -Wl,--gc-sections
LDLIBS   += $(SDL_LIBS) $(FT_LIBS) -lm $(EXTRA_LIBS)

SRCS := $(shell find src -name '*.c') $(EXTRA_SRCS)
OBJS := $(patsubst %.c,$(BUILD)/%.o,$(SRCS))
DEPS := $(OBJS:.o=.d)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@ $(LDLIBS)
	@echo "built $@"

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

clean:
	rm -rf $(BUILD) $(TARGET)

-include $(DEPS)
.PHONY: all clean
