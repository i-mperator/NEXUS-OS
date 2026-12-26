# Storage, media and ABI limits

These are current implementation contracts. Check a previous image with the new reader before changing a format or accepting a migration.

## Disks

The launcher uses two IDE devices. The first is a disposable view of the 8 MiB system image. Its read-only resources begin at LBA 1024. The kernel uses an index generated with the image. [tools/rom.py](../tools/rom.py) assigns each resource a name, role, starting sector, byte length and checksum. The package check compares the actual bytes of every standard library in the image to the verified SDK.

Home is the second device. Its size is exactly 1 MiB. [The filesystem header](../os/include/fs.h) defines 32 files, a maximum file size of 8,192 bytes and a 24-byte name field including a terminator. Names are flat ASCII components. No directories are stored. Text contents may use UTF-8.

| Structure | Current meaning |
|---|---|
| `NXHOME01` | Two 2,048-byte headers at the start of the disk. A valid entry describes a name, size, checksum, revision and storage bank. |
| `NXSAVE01` | Four optional snapshot slots, each with a header and capacity for 128,000 payload bytes. |
| `live` | The newest valid regular slot selected by the host reader. Older slots can be inspected separately. |

[tools/home.py](../tools/home.py) checks sizes, names, headers and data when reading a powered-off image. [tools/mkhome.py](../tools/mkhome.py) creates a new volume. Back up the entire disk before recovery. Never assume a snapshot exists or that it can fit every set of files. See [the user guide](OS.md).

## Source archives

A `.nex.zip` is a transfer format. [The shared reader](../tools/sources.py) validates it in memory. The [launcher](../tools/trial.py) creates a temporary Home, while [the disk tools](../tools/home.py) can create a separate writable image.

| Field | Accepted input |
|---|---|
| Container | One regular ZIP up to 96 KiB with 1–9 stored entries. No encryption or data descriptors. |
| Names | The [Home rules](../tools/mkhome.py) plus a lowercase `.nex` suffix. Names must be unique ignoring ASCII case. |
| Content | Each entry must hold 1–8,192 bytes of UTF-8 without NUL. The ZIP reader checks CRCs. |
| Order | The first entry supplies the launcher's suggested build command. [NEX](https://github.com/i-mperator/NEX/blob/main/docs/cli.md#pack-a-source-project) writes local dependencies in ASCII order after it. |

Home exports set the modification date to 1980-01-01 at midnight, the mode to `0644` and the required ZIP version to 1.0. They contain no extra fields, comments or absolute paths. The NEX reader checks the exact stored representation. Recompressing a ZIP or editing its metadata may prevent it from reopening in NEX.

No archive member can provide a ROM library. Standard modules use `@` names and come from the image. Validation of the container cannot establish whether the program is correct or safe to run.

## Guest applications

Guest binaries target the [NEXUS ELF loader](../os/image.c) and the system calls in [abi.h](../os/include/abi.h). The guest NEX compiler reads the entry file and up to eight named dependencies. Imported sources occupy separate read-only slots and diagnostics carry a module slot and byte offset. The current `N_MODULE` number is 26. Shared limits and program profiles are described in [guest NEX](NEX.md).

## Drawings and sound

| Format | Contract |
|---|---|
| NXA1 | Four 32 × 24 indexed frames, 16 colors and a mode, occupying 3,144 bytes. |
| NXM1 and NXM2 | Text scores for one bar or multiple bars. Each step carries an eight-bit chord. The tempo range is 60–180 BPM. |
| NXV1 | A fixed drawing, encoded score, optional UTF-8 caption and CRC32. The header records the caption and score byte lengths. The viewer supports up to 48 caption characters from its font repertoire. |
| Live scene | 160 × 96 indexed pixels. The direct-draw region has space for palette data and a 4 KiB state area at byte offset 16,384. |
| Audio | 48 kHz stereo output. The shared mixer handles 960-frame blocks. The host can render the same program in WebAssembly. |

The SDK owns the portable encoders and reference mixer data. OS readers live in [art.c](../os/art.c), [card.c](../os/card.c) and [music.c](../os/music.c). The [card tests](../tests/card.mjs) cover damaged data, invalid lengths and nested formats. Checksums help detect corruption. Only use sources and executable programs you trust.
