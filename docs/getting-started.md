# Build and launch NEXUS OS

The supported development target is a Linux x86-64 host and a QEMU x86-64 guest under TCG. The source checkout builds a freestanding kernel and native guest applications. The prebuilt kit can boot without the development toolchain.

If cloning with Git, use Git 2.30 or later for this [SHA-256 repository](https://docs.github.com/en/repositories/creating-and-managing-repositories/about-repositories#about-sha-256-repositories). From the repository directory, `git rev-parse --show-object-format` reports the local object format. An extracted source archive also works.

## Source prerequisites

Use Node.js 24, Python 3.10 or later, Bash, GNU Make 4.3 or later, GCC and G++ with C11 and C++17 support, GNU binutils, QEMU x86 and SeaBIOS. The Makefiles use grouped targets. The bundled atlas is sufficient for ordinary builds.

On Ubuntu 24.04, install Node.js 24 first using your usual Node distribution. Check `node --version`. For a graphical desktop install the QEMU display package too.

```sh
sudo apt-get update
sudo apt-get install -y build-essential binutils python3 qemu-system-x86 seabios qemu-system-gui
node --version
make --version
qemu-system-x86_64 --version
```

The regular build uses Node built-ins and the Python standard library. Browser tests and regenerating the font atlas have additional requirements listed in the [developer guide](development.md).

## Locate NEX

Keep a matching [NEX checkout](https://github.com/i-mperator/NEX) in `../nex` or supply the root of an extracted SDK. In a NEX checkout `make -j1 sdk` generates `build/nex-sdk.zip`. The archive contains a `nex-sdk` directory. The correct root contains `sdk.json`, `nexc` and `nexlib/`.

From this OS checkout run

```sh
export NEX_ROOT=../nex
make -j1 verify-sdk
make -j1 os
```

Set `NEX_ROOT` to an absolute path when building from another location. A path containing spaces is supported through this environment variable. The build performs no automatic download. If verification fails, compare `sha256sum "$NEX_ROOT/sdk.json"` with [nex.lock](../nex.lock) and obtain the matching SDK. Do not repin the project simply to bypass a mismatch.

## Boot and shut down

```sh
./nexus --demo --serial --silent
```

Wait for the guest prompt. Enter `help`, `build fib.nex 10` and `run fib.elf 12` separately. The two results are 55 and 144. Enter `off` when finished. To use the graphical desktop, run `./nexus --demo --silent`. Remove `--silent` to try the audio backend.

`--demo` keeps guest writes temporary. `./nexus` without this flag creates a persistent user volume in `local/` if one does not exist. You can select an existing image with `--home second.img` or set guest memory with `--ram 32`. The default is 64 MiB. More details are in the [desktop guide](OS.md).

## Build products

| Command | Output |
|---|---|
| `make -j1 os` | `build/os.img`, kernel ELF and guest applications |
| `make -j1 echo` | ECHO boot images, Studio and sample outputs |
| `make -j1 vitrazh` | Offline editor, postcard, drawing and GIF outputs |
| `make -j1 all` | OS, ECHO and Vitrazh |
| `make -j1 os-zip` | `build/NEXUS-OS.zip` with a disposable template volume and a standalone guide |
| `make -j1 bundle` | `build/NEXUS-ECHO.zip` with the independent ECHO build |

Extract a portable kit into an empty directory outside your checkout. Run `sha256sum -c SHA256SUMS` from the extracted root before editing or rebuilding. The kit includes a README, user guide and license notices.

## Troubleshooting

- If the launcher lost its executable bit, run `bash nexus --demo --serial --silent`.
- If the SDK check fails on a library, restore the reviewed source copy or unpack a fresh SDK. Unlisted, altered and missing modules fail the build.
- If the GUI cannot initialize, try the serial command above. Verify that SeaBIOS and the display backend are installed.
- If a Home volume becomes read-only, stop the guest and preserve a copy of the image. Test recovery on that copy. See [storage and recovery](OS.md).

## Try one source file

On Linux with Python 3, `/proc` and `memfd_create` support, open a NEX source file from [NEX Playground](https://github.com/i-mperator/NEX/blob/main/docs/playground.md) or your editor.

```sh
bash nexus --try "$HOME/Downloads/garden.nex" --silent
```

The launcher copies the text into an anonymous Home volume as `draft.nex`. Use Ctrl+K to find `draft`, open it in Notes and press Ctrl+R for a preview. Alternatively, type `build draft.nex 0` in the guest terminal. The file is never executed automatically. Try `bash nexus --serial --try build/sdk/examples/root.nex` and `build draft.nex 1764` for a headless example that returns 42.

To try a score, export **NXM** from the Playground or use `nexc`. From the directory containing `nexus`, run

```sh
bash nexus --try "$HOME/Downloads/orbit.nxm"
```

In the guest terminal, type `music use draft.nxm` and then `music now`. The guest validates the score on load. Press F8 to inspect it or F9 to toggle playback when audio is available. The file is never selected automatically.

Use a regular UTF-8 file of 1 to 8,192 bytes without NUL. The guest can load standard `@` modules from ROM. Only the selected file is copied. Changes to this temporary Home disappear when QEMU exits. The original file, the normal Home disk and the bundled template remain separate. Choose just one of `--try`, `--demo` and `--home`.

## Open a source project

In [NEX Playground](https://github.com/i-mperator/NEX/blob/main/docs/playground.md#work-with-several-files) select **Quarter turn**, run it and choose **Export → Project**. On Linux with Python 3, `/proc` and `memfd_create`, point the launcher at the downloaded ZIP.

```sh
bash nexus --try "$HOME/Downloads/main.nex.zip" --serial --silent
```

Alternatively, in a source checkout with the SDK already staged, create the same archive with `node build/sdk/nexc build/sdk/examples/main.nex --pack turn.nex.zip`. Use a new output name. In the portable kit, the example is ready to open with `bash nexus --try examples/turn.nex.zip --serial --silent`.

At the guest prompt, wait for each result before typing the next command.

```text
build main.nex 6
run main.elf 3
off
```

The results are `135` for a quarter turn from northeast and `360` for conflicting directions. Without `--serial`, you can also open the two files in Notes.

The launcher reads the ZIP into memory and creates a temporary Home with the original file names. It never unpacks the files onto the host or starts the program automatically. Use a regular archive of at most 96 KiB containing one to nine uncompressed UTF-8 `.nex` files. Each file must hold 1–8,192 bytes without NUL. Keep the names flat, distinct ignoring case and at most 23 ASCII characters including the extension. Start with a letter, digit, hyphen or underscore. Dots are allowed after the first character. The guest supplies `@` modules from ROM.

Inspect imported programs before building them. A successful host build cannot guarantee that the guest compiler has room for the same program. Keep your original ZIP. Edits and new files on this Home disappear at shutdown. To preserve changes, [create a separate writable Home](OS.md#keep-a-project) before starting the guest.
