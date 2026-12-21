
CXX      ?= g++
PREFIX   ?= /usr/local
DATADIR   = $(PREFIX)/share/lainwm
BIN       = lainwm
STRIP    ?= strip

PKGS      = x11 xext
XINERAMA ?= auto
XRANDR   ?= auto
ifeq ($(XINERAMA),auto)
  XINERAMA := $(if $(shell pkg-config --exists xinerama && echo y),1,0)
endif
ifeq ($(XRANDR),auto)
  XRANDR := $(if $(shell pkg-config --exists xrandr && echo y),1,0)
endif
ifeq ($(XINERAMA),1)
  PKGS += xinerama
  DEFS += -DHAVE_XINERAMA
endif
ifeq ($(XRANDR),1)
  PKGS += xrandr
  DEFS += -DHAVE_XRANDR
endif

DEFS += -DHAVE_CONFIG_H -D_GNU_SOURCE -DSHAPE \
        -DDATADIR_DEFAULT='"$(DATADIR)"'

OPT      ?= -Os
CXXFLAGS += -std=gnu++98 $(OPT) -Wall -Wno-deprecated -Wno-write-strings \
            -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections
CPPFLAGS += -I. -Isrc -include src/lainwm-compat.hh $(DEFS) \
            $(shell pkg-config --cflags $(PKGS))
LDFLAGS  += -Wl,--gc-sections -Wl,-O1 -Wl,--as-needed
LDLIBS   += $(shell pkg-config --libs $(PKGS) 2>/dev/null || echo -lX11 -lXext)

SRC := $(wildcard src/*.cc)
OBJ := $(SRC:src/%.cc=build/%.o)
DEP := $(OBJ:.o=.d)

.PHONY: all debug install uninstall clean
all: $(BIN) lainnav

lainnav: shell/lainnav.c shell/font5x7.h shell/pngmini.h shell/boot_sequence.c shell/boot_sequence.h data/backgrounds/lain-boot.ppm
	$(CC) $(OPT) -std=gnu99 -Wall -D_GNU_SOURCE -DLAINNAV_WITH_BOOT -DLAINSHELL_DATADIR_DEFAULT='"$(DATADIR)"' \
		-o $@ shell/lainnav.c shell/boot_sequence.c -lX11 -lm

lainshell: shell/lainshell.c shell/boot_sequence.c shell/boot_sequence.h data/backgrounds/lain-avatar.ppm
	$(CC) $(OPT) -std=c99 -Wall -D_GNU_SOURCE -DLAINSHELL_DATADIR_DEFAULT='"$(DATADIR)"' \
		-o $@ shell/lainshell.c shell/boot_sequence.c -lX11 -lm
	$(STRIP) --strip-unneeded $@

$(BIN): $(OBJ)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LDLIBS)
	$(STRIP) --strip-unneeded $@

build/%.o: src/%.cc | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

build:
	mkdir -p $@

debug:
	$(MAKE) clean
	$(MAKE) OPT="-O0 -g" STRIP=true all

install: all
	install -d $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(DATADIR)/styles $(DESTDIR)$(DATADIR)/backgrounds
	install -m 755 $(BIN) $(DESTDIR)$(PREFIX)/bin/
	install -m 644 data/menu $(DESTDIR)$(DATADIR)/menu
	install -m 644 data/styles/LainOS $(DESTDIR)$(DATADIR)/styles/LainOS
	install -m 644 data/backgrounds/lain-boot.ppm $(DESTDIR)$(DATADIR)/backgrounds/lain-boot.ppm
	install -m 644 data/backgrounds/lain-avatar.ppm $(DESTDIR)$(DATADIR)/backgrounds/lain-avatar.ppm
	install -m 644 data/lainwmrc $(DESTDIR)$(DATADIR)/lainwmrc
	install -m 644 data/Xresources $(DESTDIR)$(DATADIR)/Xresources
	install -m 755 lainnav $(DESTDIR)$(PREFIX)/bin/
	install -m 755 shell/lainwm-session $(DESTDIR)$(PREFIX)/bin/
	install -m 755 shell/lainwm-update $(DESTDIR)$(PREFIX)/bin/
	install -m 755 shell/lainwm-compat $(DESTDIR)$(PREFIX)/bin/
	install -d $(DESTDIR)$(PREFIX)/share/xsessions
	sed "s|@PREFIX@|$(PREFIX)|g" shell/lainwm.desktop > $(DESTDIR)$(PREFIX)/share/xsessions/lainwm.desktop

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(BIN) $(DESTDIR)$(PREFIX)/bin/lainshell $(DESTDIR)$(PREFIX)/bin/lainnav $(DESTDIR)$(PREFIX)/bin/lainwm-session $(DESTDIR)$(PREFIX)/bin/lainwm-update $(DESTDIR)$(PREFIX)/bin/lainwm-compat $(DESTDIR)$(PREFIX)/share/xsessions/lainwm.desktop
	rm -rf $(DESTDIR)$(DATADIR)

clean:
	rm -rf build $(BIN) lainshell lainnav

-include $(DEP)
