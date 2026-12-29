NAME := NoSplit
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

build/%.o: $(NAME).c runtime.h Platform.h Policy.h FileLog.h
	mkdir -p build
	$(CLANG) -target $*-apple-ios15.2 -std=c11 -Os -fvisibility=hidden -Wall -Wextra -Werror -fPIC -fstack-protector-strong -c $< -o $@

build/%.dylib: build/%.o imports/libobjc.tbd imports/libSystem.tbd
	$(LINK) -arch $* -platform_version ios 15.2 15.2 -dylib -install_name @rpath/$(LIB) -current_version $(VERSION) -compatibility_version 0.1.0 -Limports -lobjc -lSystem -no_adhoc_codesign -o $@ $<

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

TESTFLAGS := -std=c11 -O2 -Wall -Wextra -Werror -I.
test:
	mkdir -p build
	$(HOSTCC) $(TESTFLAGS) tests/behavior.c -pthread $(HOST_OBJC) -o build/behavior
	./build/behavior
	$(HOSTCC) $(TESTFLAGS) tests/test_filelog.c -o build/filelog
	./build/filelog
	$(HOSTCC) $(TESTFLAGS) tests/simulation.c -o build/simulation
	set -e; for i in $$(seq 0 31); do ./build/simulation $$i; done
	python3 tests/diagnostics.py

.PHONY: arm-test
arm-test:
	sh tests/arm.sh

clean:
	rm -rf build
