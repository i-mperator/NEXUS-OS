# Developer guide

Start with [setup](getting-started.md), then read [the architecture overview](architecture.md). Use a trusted checkout. The tests execute native programs and operate on emulated system images. Use temporary volumes for reproductions. Keep the owner’s actual `local/` directory out of tests and ZIPs.

## Verification targets

| Target | Scope |
|---|---|
| `make -j1 verify-sdk test-sdk` | Verify the locked manifest, handle changed or missing inputs, check incremental staging and serial parsing |
| `make -j1 test-docs` | Check local documentation paths and cross-references |
| `make -j1 test` | Run the application, format, scene and ECHO JavaScript tests serially |
| `make -j1 test-boot` | Compare all ECHO field bytes at the endpoints under QEMU |
| `make -j1 test-os` | Run the system scenarios in order with QEMU TCG, temporary disks and networking disabled |
| `make -j1 test-nexc-os` | Focus on guest compilation, ABI behavior and shared NEX vectors |
| `make -j1 test-kit` | Boot an extracted kit, transfer files and exercise recovery and launcher modes |
| `make -j1 test-packages` | Check the kit, checksums, links, license files and a separate ECHO rebuild |
| `make -j1 test-ui test-vitrazh` | Use a browser to exercise the two offline editors and exported data |

See the actual [system recipe](../os/os.mk) and [QEMU harness](../tests/guest.py). After `make -j1 os`, a focused test such as `python3 tests/os_modules.py` starts its own emulator. Match the complete terminating delimiter when reading a process ID. Serial reads can end in the middle of a number.

Run the default checks with one job. Keep output bounded when comparing images, PCM and binary files. For measurements, run `make bench` or the individual measurement tools separately. Benchmarks depend on host load, QEMU, tool versions and the selected image. They do not determine compatibility.

## Extended guest checks

After `make -j1 os`, exercise repeated boots and storage, then stress the compiler, desktop and emulated audio together. These commands create disposable disks. The second captures a temporary WAV without using a host playback device.

```sh
python3 tests/os_soak.py --rounds 20 --interval 0.2
python3 tests/os_mixed.py --rounds 3
```

Read `build/os/soak.json` and `build/os/mixed.json` for the status and the SHA-256 of the tested image. The source commit field is null for an archive or a modified working tree. Keep local measurements private until you have reviewed machine details.

To compare the rendered desktops of two builds, pass both image paths to `python3 tests/os_pixels.py`. The test captures Dawn and Aurora at a fixed guest clock time. The image names may coincide if they are in separate directories. Do not use a writable Home volume as a boot image.

## Optional browser checks

Use a virtual environment on Linux. The tests default to `/usr/bin/google-chrome`. Set `CHROME` for another compatible executable. The tests use Chromium's [silent Web Audio output](https://developer.chrome.com/blog/audiocontext-setsinkid/) and verify that the playback clock advances. They also launch with muted audio. A physical output device is unnecessary. The pinned accessibility dependency is fetched explicitly and its digest is checked by [fetch_axe.py](../tools/fetch_axe.py).

```sh
python3 -m venv build/ui-env
build/ui-env/bin/python -m pip install -r tests/requirements-ui.txt
python3 tools/fetch_axe.py
make -j1 PYTHON=build/ui-env/bin/python test-ui test-vitrazh
```

If a compatible browser is absent, use `build/ui-env/bin/python -m playwright install chromium`, then point `CHROME` at the installed executable. The hosted job also installs platform dependencies. With no `build/axe.js`, the local UI tests skip the accessibility portion. Generated screenshots stay under `build/`.

## Modifying the system

- For a guest application, start with [the application API](../os/apps/api.h) and an existing example such as [fib.c](../os/apps/fib.c). Keep interfaces explicit and add a real guest test for launch and exit.
- For a new syscall, update [abi.h](../os/include/abi.h), the architecture or task dispatch paths and client wrappers. Check invalid arguments and resource reclamation.
- For language changes, add portable examples and behavior checks in NEX first. Update guest NEXC and the [compatibility register](integration.md) in a coordinated change.
- For storage changes, exercise a new temporary disk, a previous valid disk, damaged headers, full capacity and rollback. Preserve the format or provide a tested migration.
- For ROM changes, check the exact packed names, roles and lengths. Run the package checks after changing image contents.

## Font regeneration

The repository includes a prebuilt atlas. [font.py](../tools/font.py) reads DejaVu Sans, Sans Bold and Sans Mono from `/usr/share/fonts/truetype/dejavu/` and writes `os/assets/atlas.bin`. For a comparison without overwriting the checked-in file, use a scratch directory with an empty `os/assets/` tree. Invoke the script by absolute path from that directory with Pillow installed. Compare its result to the original.

The reference build used Debian package `fonts-dejavu-core 2.37-8`, Pillow 13.0.0 and FreeType 2.14.3. See [the recorded hashes](font-inputs.md) and [third-party notices](../THIRD_PARTY.md) before updating any fonts.

## GitHub Actions setup

The [verification workflow](../.github/workflows/verify.yml) pins `NEX_REVISION` directly in the job environment. No Actions variable is required. When upgrading the SDK, update that value and `nex.lock` together. Use the complete commit ID of the reviewed NEX source. From the corresponding NEX checkout, run

```sh
git rev-parse --show-object-format
git rev-parse --verify HEAD
```

The NEX repository uses SHA-256, with 64 hexadecimal characters per Git object ID. The workflow accepts full-length SHA-256 and SHA-1 IDs and compares the actual checkout with the configured value before verifying the manifest. The manifest digest in `nex.lock` identifies SDK bytes. It is separate from the Git commit ID. There is no publish step or automatic lock update.

While both repositories are private, configure a repository secret `NEX_READ_TOKEN` with read-only Contents access restricted to NEX, or use an equivalent approved read-only GitHub App access strategy. Make the matching NEX revision available publicly before opening OS workflows to public contributions. Remove any temporary cross-repository secret once it is unnecessary. The public workflow ignores the private token. Checkout disables persisted credentials. For public NEX source, the workflow uses the job token by default. [GitHub does not provide repository secrets to forked pull requests](https://docs.github.com/en/actions/how-tos/write-workflows/choose-what-workflows-do/use-secrets). Keep private SDK access limited to trusted contexts and do not use a privileged event to run untrusted changes. Local verification with `NEX_ROOT` needs no GitHub credentials.
