# Only2FA

[![License: BSD 3-Clause](https://img.shields.io/badge/License-BSD%203--Clause-a56612.svg?style=flat-square&labelColor=1f1a13)](LICENSE)
[![Latest Tag](https://img.shields.io/github/v/tag/cattlecloud/Only2FA?style=flat-square&labelColor=1f1a13&color=a56612&label=Latest%20Tag)](https://github.com/cattlecloud/Only2FA/tags)
[![Run CI Tests](https://img.shields.io/github/actions/workflow/status/cattlecloud/Only2FA/ci.yaml?style=flat-square&labelColor=1f1a13&label=Run%20CI%20Tests&logo=github&color=a56612)](https://github.com/cattlecloud/Only2FA/actions/workflows/ci.yaml)

Only2FA is a free and open source macOS 2FA authenticator application.

Manage any number of websites / issuers by pasting in a given base32 secret
or `otpauth://` URL. Stores accounts in your Apple Keychain and syncs them
across your Macs through iCloud Keychain.

No Ads. No purchases. No telemetry.

Built with SwiftUI, AppKit, CryptoKit, and the Security framework.
Zero third-party dependencies.

## Features

- Supports TOTP (RFC 6238) with SHA-1, SHA-256, and SHA-512, 6-8 digits
- Create account by pasting a Base32 token; `otpauth://` URLs also work
- Live updating codes with countdown ring
- Click a row to copy the 6-8 digit code
- Accounts and secrets stored in Apple Keychain and synced by iCloud Keychain
- Append-only account records and 30-day tombstones make offline syncing safe

## Requirements

- macOS 15 or newer
- iCloud Keychain enabled with the same Apple ID on each Mac you sync
- Swift 6.4 toolchain (Command Line Tools are sufficient)
- [just](https://github.com/casey/just) Command Runner
- Go (only for `just init`, used by the website preview)

## Build and run

Debug builds use an in-memory vault so they can run without Apple's restricted
keychain-sharing entitlement. Data added locally disappears when the app
quits. Release builds always use the synchronizable iCloud Keychain store and
are signed with the distribution entitlement during `just artifact`.

```sh
just run       # build and launch a local debug build
just tests     # run the unit tests
```

To preview the website locally, see [website/README.md](website/README.md).

## Data

- Accounts and secrets: synchronizable generic-password items in Apple's
  data-protection Keychain (`service=net.cattlecloud.only2fa`), synced by
  iCloud Keychain.
- There is no local metadata file.
- Deletion writes a tombstone, removes the secret, and retires the deleted
  account's records once the tombstone is more than 30 days old.

```sh
just reset           # remove legacy local metadata from old development builds
```

## Releasing

Only2FA ships through the Mac App Store. Releases are tag-driven:

```sh
git tag v1.0.0
git push origin v1.0.0
```

Local staging without signing:

```sh
just stage 1.0.0
```

## Open Source

The `Only2FA` application is brought to you by [CattleCloud LLC](https://cattlecloud.net)
as part of the [OnlyLogins](https://onlylogins.net) project. The continuing
development and availability of these open source projects is made possible by
community member contributions from people like you.

## License

BSD-3-Clause. See [LICENSE](LICENSE).

