# Release policy

NEXUS OS currently uses the pre-release identity `0.3.0-dev.6`. It has a separate release line from NEX. A development identifier describes the current source. It does not announce a published release.

## Compatibility

Use [Semantic Versioning](https://semver.org/) for the system and launcher. During development, announce incompatible changes in a minor version, and use patch numbers for compatible fixes. Keep Home and snapshot magic values, document formats, the guest ABI and the SDK schema independently versioned. Record incompatible behavior and migration steps in [the changelog](../CHANGELOG.md). Never infer a compatible SDK from the release number alone.

## Check a workflow build

The [verification workflow](../.github/workflows/verify.yml) checks the source tree and reachable Git history before the full system job. The system job runs Gitleaks on both distribution ZIP files with two levels of archive traversal, including the bundled project. A clean scan can miss personal data. Review the file lists and commit identities before pushing.

The system job summary records both revisions, tool versions and SHA-256 digests for the staged SDK manifest, the boot and Home images, and the OS and ECHO kits. Compare the downloaded `NEXUS-OS.zip` directly with the corresponding digest. The extracted kit includes a separate `SHA256SUMS` file for checking its individual files.

## Local preparation

1. Select the reviewed NEX revision. Record the SDK digest and tested pair using [the integration procedure](integration.md).
2. Build from a clean source export with `make -j1 verify-sdk all`. Run the [verification targets](development.md). Include real boot checks and both browser suites. Clearly record anything omitted.
3. Build `make -j1 os-zip bundle` in two clean directories with the same SDK. Compare checksums of the boot image, template Home, offline applications and archives. Investigate differences before claiming repeatability.
4. Extract both kits. Verify checksums, docs, licenses, compiler examples, read-only system resources and the absence of personal volumes and recordings. Confirm that a portable boot works without Node or source checkouts.
5. Scan source and packages, check history and credits, and review font and media provenance. Record host versions, test results, selected SDK and known issues. Include recovery instructions when disk behavior changes.

Prepare a preview first. Promote a candidate only after compatibility and recovery checks. A maintainer separately approves tags, public visibility, uploads and releases. The CI job runs verification only.
