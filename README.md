# NEXUS OS

NEXUS OS is an experimental x86-64 operating system for QEMU. It boots its own kernel, runs user programs and provides a desktop with a text editor, a guest NEX compiler, interactive graphics and music tools.

![NEXUS desktop in QEMU with the Pulse scene, music controls and the application dock](docs/images/pulse.png)

The Pulse scene above was captured from the guest with `tests/os_ambient.py`. Its source is [examples/pulse.nex](examples/pulse.nex). The desktop currently uses a mixture of Russian and English.

## Start a disposable session

**From an extracted OS kit**, open the directory containing `nexus`. On Linux, with Bash, QEMU x86 and SeaBIOS installed, run

```sh
bash nexus --demo --serial --silent
```

**From source**, use a matching [NEX](https://github.com/i-mperator/NEX) checkout alongside this one or point `NEX_ROOT` at an extracted SDK. The [setup guide](docs/getting-started.md) lists the required tools and explains how to check the pinned version.

```sh
export NEX_ROOT=../nex
make -j1 verify-sdk
make -j1 os
./nexus --demo --serial --silent
```

At the guest prompt, enter one command at a time.

```text
build fib.nex 10
run fib.elf 12
off
```

Expect `55` and `144`. For a graphical session, use `./nexus --demo --silent`. Try Ctrl+K and search for `glass`. With audio available, leave off `--silent`, then use F8 followed by V for the music-responsive desktop.

Demo changes are temporary. Running without `--demo` can create or modify `local/home.img`. Shut down the guest before copying a volume. See [Home and recovery](docs/OS.md).

## How the projects fit together

The [NEX toolchain](https://github.com/i-mperator/NEX) compiles shared source programs, including the audio mixer. The OS build verifies the NEX SDK against [nex.lock](nex.lock), then consumes the checked bytes from its build directory. The guest compiler in [os/apps](os/apps) emits programs for NEXUS OS. A prebuilt OS kit boots without Node.js.

| Target | Purpose |
|---|---|
| `make -j1 os` | Build the desktop image at `build/os.img`. |
| `make -j1 test` | Run the application and ECHO JavaScript suites. |
| `make -j1 test-os` | Exercise the guest in QEMU, including the NEX compiler, Home volumes and media. |
| `make -j1 test-boot` | Compare the two visual endpoints of the separate ECHO experiment. |
| `make -j1 test-sdk test-packages` | Check SDK validation, portable boot, distribution contents and an isolated ECHO rebuild. |
| `make -j1 os-zip` | Assemble a portable kit in `build/NEXUS-OS.zip`. |

## Scope

This is a pre-release system with a single-CPU, BIOS-based QEMU target. Hardware support is narrow. Home limits files to 8,192 bytes. Some desktop services run in the kernel. Use disposable data for experiments. There is no production deployment or general hardware support claim.

The original [ECHO experiment](docs/echo.md) has its own boot image and offline Studio. Its `build/nexus.img` is separate from the desktop image.

## Documentation

- [Setup and build](docs/getting-started.md), [desktop and storage](docs/OS.md), [programming in the guest](docs/NEX.md)
- [Architecture and components](docs/architecture.md), [NEX compatibility](docs/integration.md), [formats and limits](docs/formats.md)
- [Development and testing](docs/development.md), [release process](docs/releases.md), [changelog](CHANGELOG.md)
- [Contributing](CONTRIBUTING.md), [security](SECURITY.md), [code of conduct](CODE_OF_CONDUCT.md)

See the [Apache License 2.0](LICENSE) and [third-party notices](THIRD_PARTY.md), including the terms for the font atlas.
