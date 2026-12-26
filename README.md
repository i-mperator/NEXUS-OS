# ![NEXUS OS](docs/images/dawn.webp)

<p align="center">
  <strong>NEXUS OS is an experimental x86-64 operating system for QEMU.</strong><br>
  Write a melody in <a href="https://github.com/i-mperator/NEX">NEX</a>, preview it in the editor and watch the desktop respond to the music.
</p>

<p align="center">
  <a href="#boot-the-desktop"><strong>Quick&nbsp;start</strong></a> &nbsp;·&nbsp;
  <a href="#explore-the-desktop">Desktop&nbsp;tour</a> &nbsp;·&nbsp;
  <a href="docs/NEX.md">Guest&nbsp;compiler</a> &nbsp;·&nbsp;
  <a href="docs/architecture.md">Architecture</a> &nbsp;·&nbsp;
  <a href="https://github.com/i-mperator/NEX">NEX&nbsp;↗</a>
</p>

<p align="center">
  <a href="docs/images/pulse.png"><img src="docs/images/pulse.png" width="49%" alt="Pulse running as the desktop wallpaper with a bright orange ringed planet above the lake"></a>
  <a href="docs/images/sketch-music.png"><img src="docs/images/sketch-music.png" width="49%" alt="Notes showing the NEX source of Polar beside a preview of the score at 76 BPM"></a>
  <br>
  <sub>Captured in QEMU · <a href="examples/pulse.nex">Pulse</a> on the desktop and <a href="https://github.com/i-mperator/NEX/blob/main/examples/polar.nex">Polar</a> in the editor. Select a screenshot to enlarge it.</sub>
</p>

## Boot the desktop

For a source build, use **Linux x86-64**, the [build tools and QEMU packages](docs/getting-started.md#source-prerequisites), and a matching [NEX checkout](https://github.com/i-mperator/NEX) in `../nex`. Run these commands from the OS repository root.

```sh
export NEX_ROOT=../nex
make -j1 verify-sdk
make -j1 os
./nexus --demo
```

You can also point `NEX_ROOT` at an [extracted SDK](docs/getting-started.md#locate-nex). For a silent desktop, use `./nexus --demo --silent`.

**To try a prebuilt desktop**, open a successful [main branch verification](https://github.com/i-mperator/NEXUS-OS/actions/workflows/verify.yml?query=branch%3Amain) while signed in to GitHub. Download `NEXUS-OS.zip` from Artifacts and extract it. These development kits expire after 14 days.

Open the directory containing `nexus` and run `bash nexus --demo`. The kit boots with Bash, QEMU x86 and SeaBIOS. A graphical session needs a display backend. No compiler or Node.js installation is required.

> [!NOTE]
> Both `--demo` and `--try` keep writes to Home temporary. A normal launch can create or modify `local/home.img`. Shut down the guest before copying a volume. See [Home and recovery](docs/OS.md#persistent-storage).

## Explore the desktop

<p align="center">
  <a href="docs/images/beacons.png"><img src="docs/images/beacons.png" width="49%" alt="Beacons running in the Scene window with a boat on a canal beneath a ringed planet"></a>
  <a href="docs/images/glass-studio.png"><img src="docs/images/glass-studio.png" width="49%" alt="NEX Studio previewing a four-frame Vitrazh drawing with color swatches and tools"></a>
</p>

| Try | Inside the guest |
| --- | --- |
| [Star Garden](docs/OS.md#star-garden) | Search for `garden`. Click to plant, use <kbd>1</kbd>–<kbd>8</kbd> to light flowers and <kbd>B</kbd> to put them on the desktop. |
| [Beacons](examples/beacons.nex) | Press <kbd>Ctrl</kbd> + <kbd>K</kbd>, type `bea` and press <kbd>Enter</kbd>. Steer with the arrow keys. |
| [Vitrazh](examples/glass.nex) | Search for `glass`. Press <kbd>Ctrl</kbd> + <kbd>D</kbd> to duplicate a frame before drawing. |
| [Pulse](examples/pulse.nex) | With audio available, open Music with <kbd>F8</kbd>, press <kbd>A</kbd> for the album, then <kbd>V</kbd> to put Pulse on the desktop. |
| [Koi Pond](docs/OS.md#koi-pond) | Search for `koi` and drag across the water. Use <kbd>Space</kbd> for sunset, <kbd>Enter</kbd> for rain and <kbd>B</kbd> for live wallpaper. |
| [Relay](docs/OS.md#relay) | Search for `relay`. Light all 16 cells by switching whole rows and columns. Press <kbd>Enter</kbd> for a hint. |
| [Byte counts](docs/OS.md#inspect-a-document) | Press <kbd>F12</kbd> and <kbd>Tab</kbd>. Choose **Частоты байтов** to inspect a Home file. <kbd>H</kbd> switches to HEX. |
| [Source library](docs/OS.md#your-first-session) | Press <kbd>F12</kbd> to browse the built-in programs. In search, use <kbd>Ctrl</kbd> + <kbd>Enter</kbd> to open a matching source file in Notes. |

## Compile inside the guest

Open Terminal on the desktop. On a headless host, start a serial session with `./nexus --demo --serial --silent` instead. At the guest prompt, wait for each result before entering the next command.

```text
build fib.nex 10
run fib.elf 12
off
```

The guest compiler builds `fib.elf` and evaluates Fibonacci at `10`, returning **`55`**. The second command reuses that executable and returns **`144`**. The last command shuts down the guest.

The [guest compiler](os/apps/nexc.c) emits executables for the NEXUS loader. The separate [NEX toolchain](https://github.com/i-mperator/NEX) supplies the host compiler and shared sources, including the audio mixer. The build checks the SDK against [`nex.lock`](nex.lock) before using it. See [how the projects fit together](docs/integration.md).

### Bring in a project

The portable kit includes a complete two-file example. On Linux with Python 3, start a temporary Home from the extracted kit.

```sh
bash nexus --try examples/turn.nex.zip --serial --silent
```

Type `build main.nex 6` at the guest prompt. The entry calls `compass.nex`, reads direction constants from ROM and rotates the result to **135°**. Type `off` when finished. You can also [import a project](docs/getting-started.md#open-a-source-project) from the offline NEX Playground. To keep edits, [create a separate Home image and export its sources](docs/OS.md#keep-a-project).

From a source checkout, [trace the program in a powered-off Home image](docs/OS.md#replay-a-home-program) to inspect calls and values from a particular snapshot.

## Build and test

| Target | What it does |
| --- | --- |
| `make -j1 os` | Build the desktop image at `build/os.img`. |
| `make -j1 test` | Run the application and ECHO JavaScript suites. |
| `make -j1 test-os` | Exercise the guest compiler, Home volumes, graphics and music in QEMU. |
| `make -j1 test-boot` | Compare the two visual endpoints of the separate ECHO experiment. |
| `make -j1 test-sdk test-packages` | Check SDK validation, portable boot, distribution contents and an isolated ECHO rebuild. |
| `make -j1 os-zip` | Assemble a portable kit in `build/NEXUS-OS.zip`. |

## Scope

This pre-release system targets one virtual CPU and a BIOS boot path in QEMU. The interface mixes Russian and English. Home files are limited to 8,192 bytes. Some desktop services run in the kernel. Use disposable data and trusted programs. General hardware support and production use are outside the current scope.

The original [ECHO experiment](docs/echo.md) has its own boot image, `build/nexus.img`, and an offline Studio. Use `build/os.img` for the desktop.

## Explore the project

- **Learn** · [Setup and build](docs/getting-started.md) · [Desktop and storage](docs/OS.md) · [Programming in the guest](docs/NEX.md)
- **Build** · [Architecture](docs/architecture.md) · [NEX compatibility](docs/integration.md) · [Formats and limits](docs/formats.md)
- **Develop** · [Developer guide](docs/development.md) · [Contributing](CONTRIBUTING.md) · [Release process](docs/releases.md) · [Changelog](CHANGELOG.md)

[Security](SECURITY.md) · [Code of conduct](CODE_OF_CONDUCT.md) · [Apache 2.0](LICENSE) · [Third-party notices](THIRD_PARTY.md)

[![Explore the NEX language](docs/images/language.webp)](https://github.com/i-mperator/NEX#run-your-first-program)
