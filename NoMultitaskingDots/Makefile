NAME := NoMultitaskingDots
VERSION := $(shell awk '/^Version:/ {print $$2}' control)
LIB := $(NAME).dylib
DEB := build/$(NAME)-$(VERSION).deb
DIR := build/root/var/jb/Library/MobileSubstrate/DynamicLibraries
CLANG ?= clang
LINK ?= ld64.lld
LIPO ?= llvm-lipo
LDID ?= ldid
HOSTCC ?= cc
HOST_OBJC ?= -lobjc
export SOURCE_DATE_EPOCH ?= 1798416000

.PHONY: all clean test
all: $(DEB)

build/%.o: $(NAME).c runtime.h Drag.inc
	mkdir -p build
	$(CLANG) -target $*-apple-ios15.0 -std=c11 -Os -fvisibility=hidden -Wall -Wextra -Werror -fPIC -c $< -o $@

build/%.dylib: build/%.o imports/libobjc.tbd imports/libSystem.tbd
	$(LINK) -arch $* -platform_version ios 15.0 15.2 -dylib -install_name @rpath/$(LIB) -current_version $(VERSION) -compatibility_version 1.0 -Limports -lobjc -lSystem -no_adhoc_codesign -o $@ $<

build/$(LIB): build/arm64.dylib build/arm64e.dylib
	$(LIPO) -create $^ -output $@
	$(LDID) -S $@

$(DEB): build/$(LIB) $(NAME).plist control
	rm -rf build/root
	install -d -m 755 $(DIR) build/root/DEBIAN
	install -m 755 $< $(DIR)/$(LIB)
	install -m 644 $(NAME).plist $(DIR)/
	install -m 644 control build/root/DEBIAN/
	dpkg-deb --root-owner-group -Zxz --build build/root $@

test: tests/behavior.c $(NAME).c runtime.h Drag.inc
	mkdir -p build
	$(HOSTCC) -std=c11 -Wall -Wextra -Werror tests/behavior.c -o build/behavior $(HOST_OBJC)
	set -e; for s in normal detached no-target no-dots wrong-base missing-window existing-override local-setter local-window bad-type late-load rival stress off-main-load off-main-callback duplicate nested late-setter subclass; do ./build/behavior $$s; done

	$(HOSTCC) -std=c11 -O2 -Wall -Wextra -Werror tests/drag.c -o build/drag $(HOST_OBJC)
	set -e; for s in normal fallback inherited different; do ./build/drag $$s; done

clean:
	rm -rf build
