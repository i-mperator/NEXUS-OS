OSFLAGS := $(filter-out -O3,$(KFLAGS)) -O2 -Wall -Wextra -Werror -fno-common -Ios/include -Ibuild
OS_SRC := $(sort $(wildcard os/*.c))
OS_OBJ := build/os/dsp.nex.o build/os/orbit.nex.o build/os/echo.nex.o build/os/traps.o $(patsubst os/%.c,build/os/%.o,$(OS_SRC))
OS_QEMU := qemu-system-x86_64 -m 64M -cpu max -vga std -rtc base=localtime -drive file=build/os.img,format=raw,if=ide,snapshot=on -drive file=local/home.img,format=raw,if=ide,index=1 -nic none -serial stdio -no-reboot
.PHONY: os run
os: build/os.img

build/os:
	mkdir -p $@

build/os/boot.bin: os/arch/boot.S build/os/kernel.bin | build/os
	$(CC) -DOS_CHUNKS=$$(( ($$(wc -c < build/os/kernel.bin)+32767)/32768 )) -m64 -c $< -o build/os/boot.o
	ld -m elf_x86_64 -Ttext 0x7c00 --oformat binary build/os/boot.o -o $@

build/os/%.o: os/%.c | build/os
	$(CC) $(OSFLAGS) -MMD -MP -c $< -o $@

-include $(OS_OBJ:.o=.d)

build/os/kernel.elf: $(OS_OBJ) os/layout.ld
	ld -T os/layout.ld $(OS_OBJ) -o $@

build/os/kernel.bin: build/os/kernel.elf
	objcopy -O binary $< $@

build/os.img: build/os/boot.bin build/os/kernel.bin build/os/rom.bin
	cat build/os/boot.bin build/os/kernel.bin > $@.tmp
	dd if=build/os/rom.bin of=$@.tmp bs=512 seek=1024 status=none
	truncate -s 8M $@.tmp
	mv $@.tmp $@

run: os local/home.img
	$(OS_QEMU)

build/os/traps.o: os/arch/traps.S | build/os
	$(CC) -m64 -c $< -o $@

OS_APPS := $(patsubst os/apps/%.c,build/os/%.elf,$(wildcard os/apps/*.c))
build/os/start.o: os/apps/start.S | build/os
	$(CC) -m64 -c $< -o $@

build/os/%.elf: os/apps/%.c os/apps/api.h os/include/abi.h os/apps/app.ld build/os/start.o
	$(CC) $(OSFLAGS) -Os -c $< -o build/os/$*.app.o
	ld -n -s -T os/apps/app.ld build/os/start.o build/os/$*.app.o $(filter %.nex.o %/raster.o,$^) -o $@

build/os/fib.nex.o build/os/orbit.nex.o: build/os/%.nex.o: $(SDK)/examples/%.nex
build/os/echo.nex.o: examples/echo.nex
build/os/fib.nex.o build/os/orbit.nex.o build/os/echo.nex.o: $(NEXC) | build/os
	$(SDK)/nexc $(filter %.nex,$^) -o $(@:.o=.c)
	$(CC) $(KFLAGS) -c $(@:.o=.c) -o $@

build/os/fib.elf: build/os/fib.nex.o

ROM_SOURCES := $(SDK)/examples/orbit.nex $(SDK)/examples/lens.nex $(SDK)/examples/fib.nex $(SDK)/examples/eclipse.nex examples/dunes.nex $(SDK)/examples/polar.nex $(SDK)/examples/rain.nex examples/beacons.nex examples/pulse.nex $(SDK)/examples/stats.nex $(SDK)/examples/tidy.nex $(SDK)/examples/caps.nex $(SDK)/examples/calc.nex
ROM_SOURCES += $(SDK)/examples/histogram.nex
ROM_SOURCES += examples/harp.nex examples/harmony.nex $(SDK)/examples/ask.nex $(SDK)/examples/reply.nex
ROM_SOURCES += $(SDK)/examples/garden.nex $(SDK)/examples/relay.nex $(SDK)/examples/koi.nex examples/glass.nex examples/haven.nex examples/homeward.nex

ROM_SCORES := build/os/polar.bin build/os/rain.bin
$(ROM_SCORES): build/os/%.bin: $(SDK)/examples/%.nex $(NEXC) | build/os
	node $(SDK)/tools/track.mjs $< $@
ROM_PREVIEWS := build/os/lens.bin build/os/eclipse.bin build/os/dunes.bin build/os/beacons.bin build/os/pulse.bin
build/os/dunes.bin: PREVIEW_ARGS=5 86
build/os/beacons.bin: PREVIEW_ARGS=1 21
build/os/pulse.bin: PREVIEW_ARGS=0 12
ROM_PREVIEWS += build/os/harp.bin
ROM_PREVIEWS += build/os/glass.bin build/os/garden.bin build/os/relay.bin build/os/koi.bin
build/os/koi.bin: PREVIEW_ARGS=0 12
build/os/relay.bin: PREVIEW_ARGS=0 1
build/os/garden.bin: PREVIEW_ARGS=0 12
build/os/glass.bin: PREVIEW_ARGS=0 1
build/os/harp.bin: PREVIEW_ARGS=1 32
SDK_PREVIEWS := build/os/lens.bin build/os/eclipse.bin build/os/garden.bin build/os/relay.bin build/os/koi.bin
$(SDK_PREVIEWS): build/os/%.bin: $(SDK)/examples/%.nex
$(filter-out $(SDK_PREVIEWS),$(ROM_PREVIEWS)): build/os/%.bin: examples/%.nex
$(ROM_PREVIEWS): $(NEXC) lab/field.mjs | build/os
	node $(SDK)/tools/preview.mjs $(filter %.nex,$^) $@ $(PREVIEW_ARGS)
ROM_BASE := os/assets/atlas.bin build/signal.echo build/os/dawn.sky build/os/aurora.sky $(OS_APPS) $(ROM_SOURCES)
ROM_EXTRA := $(ROM_PREVIEWS) $(ROM_SCORES) build/home.nxv
build/os/rom.bin build/os/rom.inc &: tools/rom.py os/os.mk $(NEXC) $(ROM_BASE) $(ROM_EXTRA) | build/os
	python3 tools/rom.py $(ROM_BASE) --sdk-libraries $(ROM_EXTRA)
build/os/rom.o: build/os/rom.inc

.PHONY: serial
serial: os local/home.img
	$(OS_QEMU) -display none

.PHONY: test-os
test-os: os
	python3 tests/os_sdk.py
	python3 tests/os_trace.py
	python3 tests/os_garden.py
	python3 tests/os_relay.py
	python3 tests/os_koi.py
	python3 tests/synth_cost.py
	python3 tests/os_core.py
	python3 tests/os_channels.py
	python3 tests/os_capacity.py
	python3 tests/os_rom.py
	python3 tests/os_home.py
	python3 tests/os_disk_latency.py
	python3 tests/os_snapshots.py
	python3 tests/os_vault.py
	python3 tests/os_editor.py
	python3 tests/os_tabs.py
	python3 tests/os_clipboard.py
	python3 tests/os_files.py
	python3 tests/os_find.py
	python3 tests/os_diagnostics.py
	python3 tests/os_editcode.py
	python3 tests/os_library.py
	python3 tests/os_stage.py
	python3 tests/os_directions.py
	python3 tests/os_stroke.py
	python3 tests/os_wait.py
	python3 tests/os_monitor.py
	python3 tests/os_dunes.py
	python3 tests/os_beacons.py
	python3 tests/os_music.py
	python3 tests/os_instrument.py
	python3 tests/os_inks.py
	python3 tests/os_offer.py
	python3 tests/os_glass.py
	python3 tests/os_card.py
	python3 tests/os_harp.py
	python3 tests/os_pause.py
	python3 tests/os_score.py
	python3 tests/os_settings.py
	python3 tests/os_clock.py
	python3 tests/os_playlist.py
	python3 tests/os_ambient.py
	python3 tests/os_desktop.py
	python3 tests/os_nex.py
	python3 tests/os_builds.py
	python3 tests/os_modules.py
	python3 tests/os_language.py
	python3 tests/os_signed.py
	python3 tests/os_records.py
	python3 tests/os_arrays.py
	python3 tests/os_narrow.py
	python3 tests/os_text.py
	python3 tests/os_filters.py
	python3 tests/os_workshop.py
	python3 tests/os_histogram.py
	python3 tests/os_calc.py
	python3 tests/os_quick.py
	python3 tests/os_sketch.py
	python3 tests/os_live.py
	python3 tests/os_draw.py
	python3 tests/os_render.py

local/home.img: | $(NEXC)
	mkdir -p local
	python3 tools/mkhome.py $@

build/os/dawn.sky build/os/aurora.sky &: tools/packsky.cpp os/include/sky.h build/os/sky.raw | build/os
	$(CXX) -O3 -std=c++17 -Ios/include -Wall -Wextra -Werror $< -o build/os/packsky
	build/os/packsky build/os/dawn.sky build/os/aurora.sky < build/os/sky.raw

build/os/sky.raw: tools/dawn.cpp | build/os
	$(CXX) -O3 -std=c++17 -Wall -Wextra -Werror $< -o build/os/dawn
	build/os/dawn > $@
build/os/sketch.o build/os/stage.o build/os/echo.o build/os/library.o: build/palette.h
build/os/nexc.elf: os/include/elf.h os/apps/nex_x86.h os/apps/nex_records.h os/apps/nex_modules.h build/os/raster.o
build/os/raster.o: os/apps/raster.S os/include/abi.h | build/os
	$(CC) -m64 -Ios/include -c $< -o $@

.PHONY: test-nexc-os
test-nexc-os: os
	python3 tests/os_sdk.py
	python3 tests/os_trace.py
	python3 tests/os_modules.py
	python3 tests/os_nex.py
	python3 tests/os_builds.py
	python3 tests/os_capacity.py
	python3 tests/os_language.py
	python3 tests/os_signed.py
	python3 tests/os_records.py
	python3 tests/os_arrays.py
	python3 tests/os_narrow.py
	python3 tests/os_filters.py
	python3 tests/os_offer.py
	python3 tests/os_live.py
	python3 tests/os_wait.py
	python3 tests/os_draw.py
	python3 tests/os_render.py

build/home-default.img: tools/mkhome.py $(NEXC) $(SDK)/examples/fib.nex $(SDK)/examples/lens.nex | build
	rm -f build/home-default.tmp
	python3 tools/mkhome.py build/home-default.tmp
	mv build/home-default.tmp $@

.PHONY: os-zip
os-zip: os build/home-default.img ECHO.html vitrazh
	python3 tools/release.py

.PHONY: test-os-frame
test-os-frame: os
	python3 tests/os_render.py

.PHONY: test-kit
test-kit: os-zip
	python3 tests/os_bridge.py

build/oscillators.h: $(SDK)/tools/synth.mjs $(NEXC) | build
	node $< > $@
build/os/synth.o: build/oscillators.h
build/os/dsp.nex.o: $(SDK)/profiles/dsp.nex $(NEXC) | build/os
	$(SDK)/nexc $< -o build/os/dsp.nex.c
	$(CC) $(KFLAGS) -Wall -Wextra -Werror -c build/os/dsp.nex.c -o $@

.PHONY: album
album: os
	python3 tests/os_album.py

.PHONY: soundtrack
soundtrack: os
	python3 tests/os_soundtrack.py

.PHONY: performance
performance: os
	python3 tests/os_performance.py
