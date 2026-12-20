# Security policy

NEXUS OS is experimental. The maintainers currently review reports against the main development branch. No long-term support schedule or response deadline has been established.

## Report privately

1. Open the repository's [Security tab](https://github.com/i-mperator/NEXUS-OS/security). If **Report a vulnerability** is available, submit the report privately through GitHub. See [GitHub's reporting instructions](https://docs.github.com/en/code-security/security-advisories/guidance-on-reporting-and-writing-information-about-vulnerabilities/privately-reporting-a-security-vulnerability).
2. If the private reporting button is unavailable, use the [private contact request form](https://github.com/i-mperator/NEXUS-OS/issues/new?template=private-contact.yml) to request a confidential channel from the maintainer. A public request must contain only the request for contact. If Issues are disabled, ask a repository maintainer directly for a private channel.
3. Wait for a private channel before sharing technical details. Do not post a reproduction, affected component, private source, user data or credentials in a public issue or pull request.

In the private report, identify the revision, environment, observed behavior, expected behavior and impact. Include the SDK identity, QEMU version and whether the problem involves the guest, launcher, Home tools or portable media. Provide a minimal synthetic example. Keep personal Home volumes, screenshots and recordings private.

## Scope and precautions

Relevant boundaries include the boot image, guest compiler and loader, process interfaces, Home storage, SDK verification, launch scripts and offline applications. Use a disposable Home image for tests. Keep the emulator and host patched. The system has no production isolation guarantee.

Please coordinate any public advisory with the maintainer. If a credential was accidentally disclosed, revoke or rotate it promptly and let the maintainer know through the private channel.
