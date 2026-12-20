.DEFAULT_GOAL := all
SHELL := /bin/bash
.DELETE_ON_ERROR:
CC := gcc
SDK := build/sdk
NEXC := $(SDK)/.verified
# Always check the inputs, but preserve the stamp when verified bytes are unchanged.
.PHONY: sdk verify-sdk FORCE
sdk: $(NEXC)
verify-sdk:
	python3 tools/sdk.py verify
$(NEXC): FORCE tools/sdk.py nex.lock | build
	@python3 tools/sdk.py stage
$(SDK)/%: | $(NEXC)
	@test -f "$@"

include lab/echo.mk
include os/os.mk

.PHONY: all test test-ui test-sdk test-docs test-packages clean bundle
all: os echo vitrazh

test: all
	node --test --test-concurrency=1 tests/*.mjs

# The portable archive may have been extracted under build/NEXUS, including
# someone's only writable Home. Remove generated targets by name only.
clean:
	rm -f build/{boot,kernel,base,target}.bin build/{boot,main,law,echo}.o
	rm -f build/{nexus,signal,home-default,os}.img build/kernel.elf build/lens.elf
	rm -f build/{saturn,signal}.echo build/{palette,oscillators}.h build/echo.{c,wasm}
	rm -f build/{bench,check,check.c,home-default.tmp} build/NEXUS-{ECHO,OS}.zip
	rm -f build/os/*.{o,d,nex.c} build/os/{boot,kernel,rom}.bin build/os/rom.inc build/os/{kernel.elf,dawn,sky.raw,packsky,dawn.sky,aurora.sky}
	rm -f $(OS_APPS) $(ROM_PREVIEWS) $(ROM_SCORES)
	rm -f $(VITRA_FILES) build/home.nxv

test-sdk: sdk
	python3 tests/sdk_contract.py
	python3 tests/serial_reader.py

test-docs: sdk
	python3 tests/docs.py

test-packages: test-kit bundle
	python3 tests/distribution.py

PYTHON ?= python3
test-ui: all
	$(PYTHON) tests/studio.py
	node tests/export-check.js
	python3 tests/boot.py build/letter.img build/letter-end.bin build/letter-mid.bin

build/home.nxv: tools/postcard.mjs examples/haven.nex examples/homeward.nex $(NEXC) | build
	node tools/postcard.mjs

VITRA_FILES := build/Vitrazh.html build/NEXUS-Lake.gif build/NEXUS-Home.html
VITRA_SOURCES := $(wildcard vitrazh/*.mjs) vitrazh/index.html vitrazh/theme.css $(NEXC)
VITRA_SOURCES += examples/glass.nex $(SDK)/examples/orbit.nex $(SDK)/examples/rain.nex $(SDK)/examples/polar.nex
$(VITRA_FILES) &: $(VITRA_SOURCES) build/home.nxv build/os/sky.raw | build
	node vitrazh/pack.mjs build/home.nxv

.PHONY: vitrazh test-vitrazh
vitrazh: $(VITRA_FILES)

test-vitrazh: vitrazh
	$(PYTHON) tests/vitrazh_ui.py

bundle: echo
	python3 lab/bundle.py
