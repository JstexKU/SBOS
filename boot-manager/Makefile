# SPDX-License-Identifier: MIT

CC ?= cc
CFLAGS ?= -O2
PKG_CONFIG ?= pkg-config
override CPPFLAGS += -Iinclude $(shell $(PKG_CONFIG) --cflags blkid)
override LDLIBS += $(shell $(PKG_CONFIG) --libs blkid) -lfdt
override CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Werror

TARGET = build/sbosctl
SOURCES = src/main.c src/extlinux.c src/storage.c src/registry.c src/filesystem.c src/validate.c src/mount.c src/records.c src/boot.c src/image.c src/prepare.c src/snapshot.c src/digest.c src/trust.c src/profile.c src/kexec.c src/hardware.c
HEADERS = include/sbos.h

.PHONY: all clean

all: $(TARGET)

AR ?= ar

LIBRARY = build/libsbos.a
CORE_SOURCES = $(filter-out src/main.c,$(SOURCES))
CORE_OBJECTS = $(patsubst src/%.c,build/%.o,$(CORE_SOURCES))

$(TARGET): build/main.o $(LIBRARY)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(LIBRARY): $(CORE_OBJECTS)
	$(AR) rcs $@ $^

build/%.o: src/%.c $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

clean:
	rm -rf build

.PHONY: test

test: all build/test-image build/test-snapshot build/test-trust build/test-profile
	python3 tests/test_extlinux.py
	python3 tests/test_parser_security.py
	python3 tests/test_discovery.py
	python3 tests/test_registry.py
	python3 tests/test_boot.py
	./build/test-image
	./build/test-snapshot
	./build/test-trust
	./build/test-profile

build/test-image: tests/test_image.c src/image.c $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG tests/test_image.c src/image.c $(LDFLAGS) -o $@ $(LDLIBS)

build/test-prepare: tests/test_prepare.c src/prepare.c src/image.c src/validate.c src/extlinux.c src/snapshot.c src/digest.c src/trust.c src/profile.c src/hardware.c src/kexec.c $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG tests/test_prepare.c src/prepare.c src/image.c src/validate.c src/extlinux.c src/snapshot.c src/digest.c src/trust.c src/profile.c src/hardware.c src/kexec.c $(LDFLAGS) -o $@ $(LDLIBS)

build/test-snapshot: tests/test_snapshot.c src/snapshot.c src/digest.c $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG tests/test_snapshot.c src/snapshot.c src/digest.c $(LDFLAGS) -o $@ $(LDLIBS)

build/test-trust: tests/test_trust.c src/trust.c src/digest.c $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG tests/test_trust.c src/trust.c src/digest.c $(LDFLAGS) -o $@ $(LDLIBS)

build/test-profile: tests/test_profile.c src/profile.c src/trust.c src/digest.c src/validate.c $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG tests/test_profile.c src/profile.c src/trust.c src/digest.c src/validate.c $(LDFLAGS) -o $@ $(LDLIBS)
