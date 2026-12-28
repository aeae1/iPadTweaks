NAME := ReynardDefaultLite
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

build/%-c.o: Redirect.c runtime.h
	mkdir -p build
	$(CLANG) -target $*-apple-ios15.0 -std=c11 -Os -fvisibility=hidden -Wall -Wextra -Werror -fPIC -c $< -o $@

build/%-m.o: Platform.m runtime.h
	mkdir -p build
	$(CLANG) -target $*-apple-ios15.0 -Os -Wall -Wextra -Werror -fPIC -fvisibility=hidden -fno-objc-arc -fobjc-exceptions -c $< -o $@

build/%.dylib: build/%-c.o build/%-m.o imports/libobjc.tbd imports/libSystem.tbd
	$(LINK) -arch $* -platform_version ios 15.0 15.2 -dylib -install_name @rpath/$(LIB) -current_version $(VERSION) -compatibility_version 1.0 -Limports -lobjc -lSystem -no_adhoc_codesign -o $@ $(filter %.o,$^)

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

test: tests/test.c Redirect.c runtime.h
	mkdir -p build
	$(HOSTCC) -std=c11 -O2 -Wall -Wextra -Werror tests/test.c -o build/test
	./build/test

clean:
	rm -rf build
