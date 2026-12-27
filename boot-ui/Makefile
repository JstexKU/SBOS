# SPDX-License-Identifier: MIT

CC ?= cc
CFLAGS ?= -O2
PKG_CONFIG ?= pkg-config

override CPPFLAGS += $(shell $(PKG_CONFIG) --cflags lvgl blkid)
override CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Werror
override LDLIBS += -lsbos -lblkid -lfdt
override LDLIBS += $(shell $(PKG_CONFIG) --static --libs lvgl) -lm

TARGET = build/sbos-ui

.PHONY: all clean

all: $(TARGET)

$(TARGET): src/main.c
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDFLAGS) -o $@ $(LDLIBS)

clean:
	rm -rf build
