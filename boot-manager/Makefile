# SPDX-License-Identifier: MIT

CC ?= cc
CFLAGS ?= -O2
PKG_CONFIG ?= pkg-config
override CPPFLAGS += -Iinclude $(shell $(PKG_CONFIG) --cflags blkid)
override LDLIBS += $(shell $(PKG_CONFIG) --libs blkid)
override CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Werror

TARGET = build/sbosctl
SOURCES = src/main.c src/extlinux.c src/storage.c src/registry.c src/filesystem.c src/validate.c src/mount.c
HEADERS = include/sbos.h

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $(LDFLAGS) -o $@ $(LDLIBS)

clean:
	rm -rf build

.PHONY: test

test: all
	python3 tests/test_extlinux.py
	python3 tests/test_discovery.py
