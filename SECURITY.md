# Reporting a security issue

Sign in to GitHub and [report a vulnerability privately](https://github.com/immens/enenra/security/advisories/new)
or use an existing private channel with the maintainer. If neither is available,
open an issue asking only for a private contact. Keep technical details out of
the title, body and comments.

In the private report, include the affected commit, the impact and the shortest
steps to reproduce the problem on a test device. Mention whether you used the
default or [protected storage profile](firmware/README.md#project-nvs-protection-profiles)
and whether the device was on the LAN or its setup network.

Use test credentials. Omit passwords, API keys, session cookies, network identifiers
and location data. Send only the relevant redacted log lines. Keep flash dumps and
diagnostic bundles private.

Enenra is in alpha. The default firmware stores settings and credentials in
unencrypted flash. Use it on a trusted test network.
