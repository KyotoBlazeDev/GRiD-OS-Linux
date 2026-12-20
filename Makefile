CC ?= cc
PKG_CONFIG ?= pkg-config
CFLAGS ?= -O2 -g
WARNINGS = -Wall -Wextra -Wpedantic
BUILD_DIR ?= .build/executive
CORE = src/executive-core.c
SOURCES = src/executive.c $(CORE)
HEADERS = src/executive-core.h src/window-mode.h

.PHONY: all gtk3 gtk4 test check-build-deps
all: gtk3 gtk4

check-build-deps:
	@$(PKG_CONFIG) --print-errors --exists gtk+-3.0 'gtk4 >= 4.12' gio-unix-2.0 fontconfig || { \
		echo 'Install the Trixie build dependencies: pkg-config libgtk-3-dev libgtk-4-dev libfontconfig-dev' >&2; \
		exit 1; \
	}

gtk3: $(BUILD_DIR)/grid-executive-gtk3
gtk4: $(BUILD_DIR)/grid-executive-gtk4
test: $(BUILD_DIR)/test-executive $(BUILD_DIR)/test-compass $(BUILD_DIR)/test-media
	$(BUILD_DIR)/test-executive
	$(BUILD_DIR)/test-compass
	$(BUILD_DIR)/test-media

$(BUILD_DIR):
	mkdir -p "$@"

$(BUILD_DIR)/grid-executive-gtk3: $(SOURCES) $(HEADERS) | $(BUILD_DIR)
	$(PKG_CONFIG) --print-errors --exists gtk+-3.0 gio-unix-2.0
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARNINGS) $(SOURCES) $(LDFLAGS) \
		$$($(PKG_CONFIG) --cflags --libs gtk+-3.0 gio-unix-2.0) -o "$@"

$(BUILD_DIR)/grid-executive-gtk4: $(SOURCES) $(HEADERS) | $(BUILD_DIR)
	$(PKG_CONFIG) --print-errors --exists 'gtk4 >= 4.12' gio-unix-2.0
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARNINGS) $(SOURCES) $(LDFLAGS) \
		$$($(PKG_CONFIG) --cflags --libs gtk4 gio-unix-2.0) -o "$@"

$(BUILD_DIR)/test-executive: tests/test-executive.c $(CORE) $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARNINGS) -Isrc tests/test-executive.c $(CORE) $(LDFLAGS) \
		$$($(PKG_CONFIG) --cflags --libs gio-unix-2.0) -o "$@"

COMPASS_SOURCES = src/compass.c src/compass-core.c src/media-ui.c src/media-core.c $(CORE)
COMPASS_HEADERS = src/compass-core.h src/media-ui.h src/media-core.h $(HEADERS)

gtk3: $(BUILD_DIR)/grid-compass-gtk3
gtk4: $(BUILD_DIR)/grid-compass-gtk4

$(BUILD_DIR)/grid-compass-gtk3: $(COMPASS_SOURCES) $(COMPASS_HEADERS) | $(BUILD_DIR)
	$(PKG_CONFIG) --print-errors --exists gtk+-3.0 gio-unix-2.0 fontconfig
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARNINGS) $(COMPASS_SOURCES) $(LDFLAGS) \
		$$($(PKG_CONFIG) --cflags --libs gtk+-3.0 gio-unix-2.0 fontconfig) -o "$@"

$(BUILD_DIR)/grid-compass-gtk4: $(COMPASS_SOURCES) $(COMPASS_HEADERS) | $(BUILD_DIR)
	$(PKG_CONFIG) --print-errors --exists 'gtk4 >= 4.12' gio-unix-2.0 fontconfig
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARNINGS) $(COMPASS_SOURCES) $(LDFLAGS) \
		$$($(PKG_CONFIG) --cflags --libs gtk4 gio-unix-2.0 fontconfig) -o "$@"


$(BUILD_DIR)/test-compass: tests/test-compass.c src/compass-core.c src/compass-core.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARNINGS) -Isrc tests/test-compass.c src/compass-core.c $(LDFLAGS) \
		$$($(PKG_CONFIG) --cflags --libs glib-2.0) -o "$@"


$(BUILD_DIR)/test-media: tests/test-media.c src/media-core.c src/media-core.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARNINGS) -Isrc tests/test-media.c src/media-core.c $(LDFLAGS) \
		$$($(PKG_CONFIG) --cflags --libs gio-unix-2.0) -o "$@"
