# Contributing to NEXUS OS

Read the [setup instructions](docs/getting-started.md), [architecture](docs/architecture.md) and [developer guide](docs/development.md). Keep a change focused on one observable behavior. Discuss a breaking interface or major new dependency before undertaking a large change.

## Report a problem

Use the bug form with the exact revision, host tools, target, a minimal reproduction, expected behavior and actual output. For QEMU issues include guest memory, display and sound modes and whether the issue reproduces with a fresh demo Home. Remove personal paths and any credentials. Use [private reporting](SECURITY.md) for sensitive issues.

## Develop and verify

1. Select the reviewed SDK with `NEX_ROOT`. Verify it with `make -j1 verify-sdk`.
2. Run `make -j1 all test test-boot`, then `make -j1 test-os` for kernel, guest, storage or interface changes. Use temporary images.
3. For packaging, run `make -j1 test-sdk test-packages`. For editor changes, include the appropriate browser tests. Document any missing prerequisite.
4. Update [the integration notes](docs/integration.md) when SDK or guest behavior changes. For new input formats include malformed input and recovery cases.

Follow the existing source style. Keep generated binaries and local data out of Git. The checked-in font atlas needs its generation instructions, input digests and notices. Include provenance and redistribution terms for new third-party materials.

## Submit a pull request

Describe the problem, implementation, affected interfaces, tests actually run and known limitations. Include a small example for user-visible changes. Update the [changelog](CHANGELOG.md) under Unreleased and check English documentation links. Mention any migration, rollback or compatibility implications. Never attach credentials or personal data.

Only submit work you have permission to contribute under the repository's [license](LICENSE). Follow the [community guidelines](CODE_OF_CONDUCT.md).
