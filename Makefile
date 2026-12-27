PREFIX ?= /usr/local
prefix_dir = $(DESTDIR)$(PREFIX)
app_dir = $(prefix_dir)/lib/asciispace
WAYLAND_PROTOCOLS ?= $(shell pkg-config --variable=pkgdatadir wayland-protocols)

CFLAGS += -std=gnu11 -O3 -Wall -Wextra -Werror -Ibuild $(shell pkg-config --cflags wayland-client)
LDLIBS += $(shell pkg-config --libs wayland-client wayland-cursor) -lm
all: plugin/asciispace

studio: all build/asciispace-studio

studio_flags = -DASCIISPACE_VERSION='"$(shell cat VERSION)"' $(shell pkg-config --cflags Qt6Widgets Qt6Network)
studio_libs = $(shell pkg-config --libs Qt6Widgets Qt6Network)
build/studio-ui-test: studio_source = tests/studio-qt.cpp
build/studio-ui-test: tests/studio-qt.cpp tests/slider-value.h
build/asciispace-studio: studio_source = desktop/native/main.cpp
build/asciispace-studio build/studio-ui-test: VERSION desktop/native/main.cpp $(wildcard desktop/native/*.h) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -O2 -Wall -Wextra -fPIC -DQT_NO_DEBUG $(studio_flags) $(studio_source) $(LDFLAGS) $(studio_libs) -o $@.tmp
	mv $@.tmp $@

check-studio-ui: all build/studio-ui-test
	timeout 60 build/studio-ui-test $(STUDIO_SCREENSHOTS)
.PHONY: check-studio-ui

build:
	mkdir -p build

build/assets.h: engine/assets.mjs ascii.mjs art.mjs glyphs.mjs silhouettes.mjs | build
	node $< > $@.tmp && mv $@.tmp $@

build/readme-demos: scripts/demos.c desktop/portable/input.h desktop/portable/wall.h $(wildcard engine/*.h) build/assets.h
	$(CC) $(CPPFLAGS) -std=gnu11 -O3 -Wall -Wextra -Werror -Wno-unused-function -Ibuild -Iengine $< $(LDFLAGS) -lm -o $@

demos: build/readme-demos
	node scripts/demos.mjs
.PHONY: demos

build/wall-catalog.h: desktop/portable/catalog.mjs desktop/scenes.mjs | build
	node $< > $@.tmp && mv $@.tmp $@

build/portable-test: tests/portable.c desktop/portable/wall.c desktop/portable/input.h desktop/portable/wall.h $(wildcard engine/*.h) build/assets.h build/wall-catalog.h
	$(CC) $(CPPFLAGS) -std=gnu11 -O2 -Wall -Wextra -Werror -Wno-unused-function -Ibuild -Iengine $< $(LDFLAGS) -lm -o $@

check-portable: build/portable-test
	build/portable-test
.PHONY: check-portable

build/studio-models.h: desktop/portable/models.mjs desktop/scenes.mjs | build
	node $< > $@.tmp && mv $@.tmp $@

build/portable-fixtures.json: tests/portable-fixtures.mjs desktop/scenes.mjs | build
	node $< > $@.tmp && mv $@.tmp $@

build/portable-%.o: desktop/portable/%.c desktop/portable/wall.h desktop/portable/input.h $(wildcard engine/*.h) build/assets.h build/wall-catalog.h
	$(CC) $(CPPFLAGS) -std=gnu11 -O2 -Wall -Wextra -Werror -Wno-unused-function -Ibuild -Iengine -c $< -o $@

portable_objects = build/portable-wall.o build/portable-frame.o
portable_headers = VERSION $(wildcard desktop/native/*.h desktop/portable/*.h) desktop/native/main.cpp build/studio-models.h
qt_test = $(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -fPIC -DQT_NO_DEBUG -O2 -Wall -Wextra -Ibuild $(studio_flags)

build/portable-studio-test: tests/portable-studio.cpp tests/studio-qt.cpp tests/slider-value.h $(portable_headers) $(portable_objects)
	$(qt_test) $< $(portable_objects) $(LDFLAGS) $(studio_libs) -o $@

build/library-test: tests/library.cpp desktop/portable/library.h | build
	$(qt_test) $< $(LDFLAGS) $(shell pkg-config --libs Qt6Gui) -o $@

check-portable-studio: check-portable build/library-test build/portable-fixtures.json build/portable-studio-test
	build/library-test
	timeout 60 build/portable-studio-test $(PORTABLE_SCREENSHOTS)
.PHONY: check-portable-studio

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

plugin/asciispace: engine/main.c engine/desktop.h engine/pointer.h engine/lock.h engine/stream.h engine/preview.h engine/thumbnail.h engine/render.h engine/motion.h engine/scenery.h engine/collection.h engine/jupiter.h engine/seasons.h engine/space.h engine/koi.h engine/hamster.h engine/reef.h engine/architecture.h $(wildcard engine/nature*.h) engine/orbits.h engine/orbits-data.h engine/picture.h build/assets.h build/layer.h build/viewporter.h build/layer.c build/xdg.c build/viewporter.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $(filter %.c,$^) $(LDLIBS) -o build/asciispace
	mv build/asciispace $@

build/%-test: tests/%.c engine/render.h engine/motion.h engine/scenery.h engine/collection.h engine/jupiter.h engine/seasons.h engine/space.h engine/koi.h engine/hamster.h engine/reef.h engine/architecture.h $(wildcard engine/nature*.h) engine/orbits.h engine/orbits-data.h engine/picture.h build/assets.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -Iengine $< -lm -o $@

check-desktop: studio build/picture-test build/motion-test check-portable
	node --test *.test.mjs tests/*.test.mjs
	bash packaging/check-studio.sh build/asciispace-studio desktop/studio.mjs
	plugin/asciispace --check
	build/picture-test
	build/motion-test

check: check-desktop
	noctalia plugins lint plugin
.PHONY: all studio check check-desktop

# Keep an installable copy for Noctalia hosts predating [[layer]].
legacy: all
	mkdir -p build/legacy/translations
	cp plugin/asciispace plugin/astronomy-license.txt plugin/browse.mjs $(filter-out plugin/service.luau plugin/desktop.luau,$(wildcard plugin/*.luau)) build/legacy/
	cp plugin/translations/*.json build/legacy/translations/
	sed -e 's/^plugin_api = 40$$/plugin_api = 25/' -e '/^\[\[setting\]\]/,$$d' plugin/plugin.toml > build/legacy/plugin.toml
	sed 's/^local native = .*/local native = false/' plugin/service.luau > build/legacy/service.luau
.PHONY: legacy

build/wayland-license.txt: build/layer.xml build/xdg.xml build/viewporter.xml
	sed -n '/<copyright>/,/<\/copyright>/{ /copyright>/!p; }' $^ > $@

install: studio build/wayland-license.txt
	install -Dm755 asciispace "$(app_dir)/asciispace"
	install -Dm644 png.mjs "$(app_dir)/png.mjs"
	install -Dm644 -t "$(app_dir)/desktop" desktop/*.mjs
	install -Dm755 build/asciispace-studio "$(app_dir)/desktop/asciispace-studio"
	install -Dm755 plugin/asciispace "$(app_dir)/plugin/asciispace"
	install -Dm644 -t "$(app_dir)/plugin" plugin/plugin.toml plugin/*.luau plugin/browse.mjs plugin/astronomy-license.txt
	install -Dm644 -t "$(app_dir)/plugin/translations" plugin/translations/*.json
	install -d "$(prefix_dir)/bin"
	ln -sfnT ../lib/asciispace/asciispace "$(prefix_dir)/bin/asciispace"
	ln -sfnT ../lib/asciispace/plugin/asciispace "$(prefix_dir)/bin/asciispace-render"
	install -Dm644 -t "$(prefix_dir)/share/applications" packaging/asciispace.desktop
	install -Dm644 -t "$(prefix_dir)/share/icons/hicolor/scalable/apps" packaging/asciispace.svg
	install -Dm644 -t "$(prefix_dir)/share/licenses/asciispace" LICENSE plugin/astronomy-license.txt build/wayland-license.txt
	install -Dm644 -t "$(prefix_dir)/share/doc/asciispace" README.md docs/packages.md
	install -Dm644 -t "$(prefix_dir)/share/gnome-shell/extensions/asciispace@dr6m6" integrations/gnome/*
	install -Dm644 -t "$(prefix_dir)/share/plasma/wallpapers/io.github.dr6m6.asciispace" integrations/kde/metadata.json
	install -Dm644 -t "$(prefix_dir)/share/plasma/wallpapers/io.github.dr6m6.asciispace/contents/ui" integrations/kde/contents/ui/*

dist: check-desktop
	bash packaging/dist.sh
.PHONY: install dist
