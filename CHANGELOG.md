# Changelog

Changes here describe work on the development branch. Version identifiers and release dates are added when a release is approved.

## Unreleased

### Added

- [Home trace](docs/OS.md#replay-a-home-program) for replaying selected sources and optional document input from a powered-off image or a saved version with the locked NEX SDK.

- [Byte counts and HEX previews](docs/OS.md#inspect-a-document) in the filter workshop. The terminal prints a summary or saves the same 512-byte table as NEX.

- [Koi Pond](docs/OS.md#koi-pond) in the F12 library, search and live desktop. The scene uses the locked NEX source and reacts to eight music voices.

- [Fixed-size arrays in packed records](docs/NEX.md#count-bytes-with-an-array) in the guest compiler, including `countof`, checked indexing and editor diagnostics.

- [Home project transfers](docs/OS.md#keep-a-project). Create a separate writable disk from a source ZIP and export selected files for NEX Playground or `nexc`, including from a saved slot.
- Open [NEX source projects](docs/getting-started.md#open-a-source-project) with `--try FILE.nex.zip`. The portable kit includes a two-file demo with a ROM dependency.
- Notes highlights `match` and the small integer field types used by the guest compiler.
- [Relay](docs/OS.md#relay), an eight-level NEX puzzle that waits for input between moves. The guest and browser use the same source.
- Integer `match` expressions in the guest compiler. The shared Compass example and native compiler tests cover signed labels, nested results and fallback behavior.
- A [temporary source session](docs/getting-started.md#try-one-source-file) on Linux. Use `--try FILE.nex` for a source or `--try FILE.nxm` for a score from the Playground. Each opens a separate anonymous Home disk.
- A downloadable portable kit on verified pushes. Its tests launch the extracted system, run an imported program and load a score from the SDK.
- Vitrazh shares its playback engine with NEX Playground through the SDK.
- Star Garden in the workshop, launcher and desktop wallpaper picker. Its NEX source comes from the pinned SDK.
- The guest compiler supports binary literals, digit separators and lazy conditional expressions. The language suite compares native results against the NEX host and checks malformed programs.
- A content-pinned NEX SDK build with explicit ROM library roles and shared Wasm and guest examples.
- Checks for SDK integrity, serial reads split across a process ID, delayed Home writes and offline distribution contents.
- English system, storage, guest compiler and development guides. The portable and ECHO kits include their own instructions, notices and checksums.

### Changed

- The OS build consumes portable compiler tools and the mixer through `NEX_ROOT` and `nex.lock`.
- ECHO has reusable build rules and can be rebuilt from its standalone source kit.
- A demo postcard uses an impersonal caption in the distribution.

### Fixed

- The IDE driver allows delayed I/O to finish while retaining a bounded wait. A regression checks persistence after a cold remount.
- The guest harness waits for the full process ID before terminating a filter task.

See [the release policy](docs/releases.md) for versioning and pre-release checks.
