CFLAGS += -std=gnu11 -O3 -Wall -Wextra -Werror -Ibuild $(shell pkg-config --cflags wayland-client)
LDLIBS += $(shell pkg-config --libs wayland-client wayland-cursor) -lm
all: plugin/asciispace

build:
	mkdir -p build

build/assets.h: engine/assets.mjs ascii.mjs art.mjs glyphs.mjs silhouettes.mjs | build
	node $< > $@.tmp && mv $@.tmp $@

build/layer.xml: engine/wlr-layer-shell-unstable-v1.xml | build
	cp $< $@
build/xdg.xml: | build
	cp $(WAYLAND_PROTOCOLS)/stable/xdg-shell/xdg-shell.xml $@
build/viewporter.xml: | build
	cp $(WAYLAND_PROTOCOLS)/stable/viewporter/viewporter.xml $@
build/%.h: build/%.xml
	wayland-scanner client-header $< $@
build/%.c: build/%.xml
	wayland-scanner private-code $< $@

plugin/asciispace: engine/main.c engine/pointer.h engine/lock.h engine/stream.h engine/preview.h engine/render.h engine/motion.h engine/scenery.h engine/collection.h engine/jupiter.h engine/seasons.h engine/space.h engine/koi.h engine/hamster.h engine/reef.h engine/orbits.h engine/orbits-data.h engine/picture.h build/assets.h build/layer.h build/viewporter.h build/layer.c build/xdg.c build/viewporter.c
	$(CC) $(CFLAGS) $(filter %.c,$^) $(LDLIBS) -o build/asciispace
	mv build/asciispace $@

build/%-test: tests/%.c engine/render.h engine/motion.h engine/scenery.h engine/collection.h engine/jupiter.h engine/seasons.h engine/space.h engine/koi.h engine/hamster.h engine/reef.h engine/orbits.h engine/orbits-data.h engine/picture.h build/assets.h
	$(CC) $(CFLAGS) -Iengine $< -lm -o $@

check: all build/picture-test build/motion-test
	node --test
	noctalia plugins lint plugin
	plugin/asciispace --check
	build/picture-test
	build/motion-test
.PHONY: all check

# Keep an installable copy for Noctalia hosts predating [[layer]].
legacy: all
	mkdir -p build/legacy/translations
	cp plugin/asciispace plugin/astronomy-license.txt plugin/browse.mjs $(filter-out plugin/service.luau plugin/desktop.luau,$(wildcard plugin/*.luau)) build/legacy/
	cp plugin/translations/*.json build/legacy/translations/
	sed -e 's/^plugin_api = 40$$/plugin_api = 25/' -e '/^\[\[setting\]\]/,$$d' plugin/plugin.toml > build/legacy/plugin.toml
	sed 's/^local native = .*/local native = false/' plugin/service.luau > build/legacy/service.luau
.PHONY: legacy
