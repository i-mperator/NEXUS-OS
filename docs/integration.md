# NEX compatibility register

NEXUS OS consumes a named set of files from [NEX](https://github.com/i-mperator/NEX). The SDK contains the host compiler, six library modules, a shared raster palette, a portable audio mixer, examples and reference vectors. The OS owns the native guest compiler, system calls and image formats.

## Development pair

| NEXUS OS | NEX | Manifest schema | Compatibility identity |
|---|---|---|---|
| `0.3.0-dev.0` | `0.3.0-dev.0` | 1 | [nex.lock](../nex.lock) pins the full SHA-256 of `sdk.json`. |

The [verification workflow](../.github/workflows/verify.yml) selects NEX commit `464c27c4f64ded731d479c6150fd70000fe08575d6623867eaaa78667a9ee3f7`. The [CI setup guide](development.md#github-actions-setup) explains access while both repositories are private.

This row refers to a local development pair. It is not a published release. The lock is authoritative for byte-level compatibility. A change to a source file, role or example may invalidate the lock even within the same development version.

## Build from a sibling checkout

Keep the two projects at `../nex` and `../nexus-os`. From the OS root run

```sh
export NEX_ROOT=../nex
make -j1 verify-sdk
make -j1 test-sdk
make -j1 os
python3 tests/os_sdk.py
```

An extracted `nex-sdk` directory works in place of `../nex`. [tools/sdk.py](../tools/sdk.py) validates the manifest against the lock and checks file sizes, digests, roles, regular paths and the required library set. The compiler runs only from the verified copy in `build/sdk/`. Source builds do not download missing tools or silently switch branches.

## Observable behavior

`tests/os_sdk.py` compares each ROM library against the locked bytes. It runs the SDK's Fibonacci and integer-root examples with the same arguments under host Wasm and native guest execution. The guest implementation resolves `@math.nex` from ROM. The integer root of 1,764 is 42.

The host and guest support different executable targets. A host Linux raster ELF writes a P6 picture. A guest NEXUS ELF uses the system's loader and ABI. Keep results comparable at the source and data-format boundaries. The guest has additional Home and executable size limits.

## Update procedure for maintainers

1. Review the NEX changes, including any interface, library, output or profile change. Build and test a fresh SDK in its own checkout.
2. Select that checkout with `NEX_ROOT`. After reviewing its provenance, run `python3 tools/sdk.py pin` in an OS development branch. This is the explicit command that updates `nex.lock`.
3. Review the lock diff and SDK library roles. Run `make -j1 test-sdk all test test-boot test-os test-packages` and the browser suites. Compare fresh images to a clean second build and test at least one previous valid Home volume.
4. Record the tested pair, required migrations and any known divergence. Update `NEX_REVISION` in CI and the commit ID above to the same reviewed NEX revision. Keep the previous SDK and lock for rollback.

Shortcuts to a different lock defeat the purpose of this check. If a normal build fails, restore the matching SDK or use the process above for a deliberate update.
