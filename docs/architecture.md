# System architecture

NEXUS OS targets one emulated x86-64 processor, a BIOS boot path, a standard VGA device, IDE disks and optional AC97 audio. QEMU provides the hardware model. The kernel, desktop, guest applications and guest NEX compiler are built from this repository and the locked NEX SDK.

```mermaid
flowchart TD
    BIOS["SeaBIOS"] --> Boot["os/arch/boot.S"]
    Boot --> Kernel["Kernel and interrupt handlers"]
    Kernel --> Desktop["Desktop, files, apps and media services"]
    Kernel --> Tasks["Guest processes and loader"]
    Tasks --> Compiler["Guest NEXC"]
    Compiler --> Tasks
    Desktop --> Home["Writable Home disk"]
    Kernel --> ROM["Read-only resources"]
    SDK["Verified NEX SDK"] --> Build["Host build tools"]
    Build --> ROM
    Build --> Kernel
```

## Build and boot

[os/os.mk](../os/os.mk) builds the freestanding C and assembly code, compiles selected NEX programs to C, links the kernel with [os/layout.ld](../os/layout.ld), and constructs an 8 MiB disk. The boot sector precedes the kernel. The ROM region begins at sector 1024. [tools/rom.py](../tools/rom.py) packs assets and emits the kernel-side index. It takes library roles from the verified SDK manifest and checks names, lengths and space.

[os/arch/boot.S](../os/arch/boot.S) loads the kernel. [os/main.c](../os/main.c) initializes memory, architecture, storage, audio, preferences, desktop and the console. The main loop services audio, input and rendering, schedules tasks and idles when appropriate. [os/arch/traps.S](../os/arch/traps.S) handles low-level trap entry.

## Processes and applications

- [Memory management](../os/memory.c), [the image loader](../os/image.c) and [the scheduler](../os/task.c) manage task address spaces, images and execution. The current task table holds 16 slots. A 100 Hz PIT drives the single-CPU scheduler.
- [The ABI header](../os/include/abi.h) defines system call numbers and data limits. Guest user programs use `int 0x80`. The application wrapper is [os/apps/api.h](../os/apps/api.h). These interfaces are specific to NEXUS.
- [Guest NEXC](../os/apps/nexc.c) is a freestanding guest program. It reads a source snapshot, requests modules through the ABI and emits a NEXUS ELF. [Build handling](../os/build.c) manages publication of outputs and diagnostics. The [module loader](../os/apps/nex_modules.h), [record handling](../os/apps/nex_records.h) and [x86 emitter](../os/apps/nex_x86.h) share the compiler's implementation.
- [Channels](../os/channel.c) connect cooperating programs. [Filters](../os/filter.c) operate on document snapshots. [Document offers](../os/offer.c) let a user explicitly accept output from an application.

The desktop and several applications execute in kernel space. User-mode separation for guest programs does not provide complete isolation of every component. Keep experiments on disposable images.

## Desktop, audio and storage

| Component | Source and behavior |
|---|---|
| Display and input | [Video](../os/video.c), [input](../os/input.c), [UI](../os/ui.c) and [desktop](../os/desktop.c) provide software composition for a 1024 × 768 display. |
| Editing and launch | [Notes](../os/notes.c), [source editing](../os/editcode.c), [search](../os/quick.c) and [workshop](../os/workshop.c) connect editable documents to tools and built-in samples. |
| Scenes and art | [Stage](../os/stage.c), [sketch](../os/sketch.c), [ambient rendering](../os/ambient.c) and [cards](../os/card.c) connect interactive scenes, artwork and the desktop. |
| Audio | [Audio device](../os/audio.c), [synthesis](../os/synth.c), [music](../os/music.c) and an SDK-supplied NEX mixer produce stereo output. The host can render the same score using Wasm. |
| Disks | [ATA](../os/ata.c), [ROM](../os/rom.c), [Home](../os/fs.c) and [snapshot management](../os/vault.c) distinguish read-only system resources from editable files. |

The [source archive reader](../tools/sources.py) is shared by the Linux trial launcher and the powered-off Home tools. Both use the same [volume writer](../tools/mkhome.py). An export reads one verified disk version and only writes the source names selected by the user. Dependency resolution stays in the compilers.

See [formats and limits](formats.md) for storage details. The current desktop has no supported physical-hardware installation, SMP, networking, USB or UEFI boot path.

## Companion experiments

The [ECHO experiment](echo.md) in `kernel/` builds its own small system. The desktop ROM consumes a generated ECHO capsule. Studio and Vitrazh use separate offline packers that embed approved SDK code and locally generated assets. Vitrazh and NEX Playground embed the same Web Audio player from the pinned SDK's `core/sound.mjs`. The guest uses its own AC97 driver. The build verifies those boundaries through [SDK checks](../tests/sdk_contract.py), [guest comparison tests](../tests/os_sdk.py) and [distribution tests](../tests/distribution.py).
