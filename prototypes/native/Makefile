# Arch Linux x86-64, one native Wayland executable.
CXX ?= g++
out := build/wayland
app := dist/cosmos
pkgs := wayland-client wayland-cursor xkbcommon pangocairo libsystemd freetype2 libcrypto
protocols := $(shell pkg-config --variable=pkgdatadir wayland-protocols)
schemas := xdg-shell viewporter fractional-scale-v1 xdg-toplevel-icon-v1 xdg-activation-v1
vpath %.xml $(protocols)/stable/xdg-shell:$(protocols)/stable/viewporter:$(protocols)/staging/fractional-scale:$(protocols)/staging/xdg-toplevel-icon:$(protocols)/staging/xdg-activation
headers := $(schemas:%=$(out)/%.h)
objects := $(schemas:%=$(out)/%.o) $(out)/fonts.o
sources := $(wildcard src/*.hpp src/wayland/*.hpp) src/version.h
CPPFLAGS += -I$(out) $(shell pkg-config --cflags $(pkgs))
CXXFLAGS += -std=c++20 -Os -Wall -Wextra -Wno-missing-field-initializers -ffunction-sections -fdata-sections -fPIE -pthread
LDLIBS += $(shell pkg-config --libs $(pkgs)) -pthread
LDFLAGS += -pie -Wl,--gc-sections,-z,noexecstack,-z,relro,-z,now

.PHONY: all test preview
all: $(app)

$(out) dist:
	mkdir -p $@

$(out)/%.h: %.xml | $(out)
	wayland-scanner client-header $< $@

$(out)/%.c: %.xml | $(out)
	wayland-scanner private-code $< $@

$(out)/%.o: $(out)/%.c
	$(CC) -fPIC -c $< -o $@

$(out)/fonts.o: art/fonts/neo.woff2 art/fonts/neob.woff2 \
                art/fonts/operator.woff2 art/fonts/operatorb.woff2 art/fonts/font-notices.txt | $(out)
	ld -r -b binary -o $@ $^
	objcopy --rename-section .data=.rodata,alloc,load,readonly,data,contents $@

$(app): src/wayland/main.cpp $(sources) $(headers) $(objects) | dist
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(objects) $(LDFLAGS) $(LDLIBS) -s -o $@

$(out)/checks: tests/checks.cpp $(sources) | $(out)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDFLAGS) $(LDLIBS) -o $@

$(out)/ui: tests/wayland.cpp $(wildcard tests/*.hpp) $(sources) $(headers) $(objects)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(objects) $(LDFLAGS) $(LDLIBS) -o $@

test: $(app) $(out)/checks $(out)/ui
	$(out)/checks
	dbus-run-session -- $(out)/ui

preview: $(app)
	mkdir -p $(out)/preview
	cd $(out) && ../../$(app) --preview
