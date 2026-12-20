# Used in the OS checkout and in the standalone ECHO source kit.
KFLAGS := -std=c11 -O3 -m64 -mno-red-zone -mgeneral-regs-only -ffreestanding -fno-stack-protector -fno-pie -fno-asynchronous-unwind-tables
QEMU := qemu-system-x86_64 -m 32M -drive file=build/nexus.img,format=raw,if=ide,readonly=off,snapshot=on -nic none -serial stdio -no-reboot

.PHONY: echo boot test-boot bench signal
echo: build/nexus.img build/echo.o ECHO.html build/signal.img build/lens.elf

build:
	mkdir -p build

build/echo.%: examples/echo.nex $(NEXC) | build
	node $(SDK)/nexc $< -o $@

build/boot.bin: kernel/boot.S | build
	$(CC) -m64 -c $< -o build/boot.o
	ld -m elf_x86_64 -Ttext 0x7c00 --oformat binary build/boot.o -o $@

build/palette.h: lab/art.mjs lab/field.mjs lab/build.mjs $(NEXC) | build
	node lab/build.mjs palette

build/kernel.bin: kernel/main.c kernel/layout.ld build/palette.h build/echo.c
	$(CC) $(KFLAGS) -Wall -Wextra -Werror -Ibuild -c $< -o build/main.o
	$(CC) $(KFLAGS) -c build/echo.c -o build/law.o
	ld -T kernel/layout.ld build/main.o build/law.o -o build/kernel.elf
	objcopy -O binary build/kernel.elf $@

build/nexus.img build/base.bin build/target.bin build/saturn.echo &: build/boot.bin build/kernel.bin build/echo.wasm lab/build.mjs lab/art.mjs lab/field.mjs
	node lab/build.mjs

boot: build/nexus.img
	$(QEMU)

test-boot: build/nexus.img build/target.bin
	python3 tests/boot.py

ECHO.html: $(NEXC) $(SDK)/examples/lens.nex studio/index.html studio/app.mjs studio/theme.css studio/pack.mjs lab/contracts.mjs lab/score.mjs examples/signal.json build/echo.wasm build/base.bin lab/art.mjs lab/field.mjs examples/echo.nex
	node studio/pack.mjs

build/bench: lab/bench.c build/echo.o
	$(CC) -std=c11 -O3 -Wall -Wextra -Werror $^ -o $@

bench: build/bench build/echo.wasm
	node lab/bench.mjs

build/signal.img build/signal.echo &: examples/signal.json lab/compose.mjs lab/contracts.mjs lab/score.mjs lab/field.mjs lab/art.mjs build/base.bin build/echo.wasm
	node lab/compose.mjs $< build/signal

signal: build/signal.img
	$(subst nexus.img,signal.img,$(QEMU))

build/lens.elf: $(SDK)/examples/lens.nex $(NEXC) lab/art.mjs lab/field.mjs | build
	node $(SDK)/nexc $< -o $@
