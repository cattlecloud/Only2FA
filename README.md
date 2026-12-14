# Only2FA

[![License: BSD 3-Clause](https://img.shields.io/badge/License-BSD%203--Clause-a56612.svg?style=flat-square&labelColor=1f1a13)](LICENSE)
[![Latest Tag](https://img.shields.io/github/v/tag/cattlecloud/Only2FA?style=flat-square&labelColor=1f1a13&color=a56612&label=Latest%20Tag)](https://github.com/cattlecloud/Only2FA/tags)
[![Run CI Tests](https://img.shields.io/github/actions/workflow/status/cattlecloud/Only2FA/ci.yaml?style=flat-square&labelColor=1f1a13&label=Run%20CI%20Tests&logo=github&color=a56612)](https://github.com/cattlecloud/Only2FA/actions/workflows/ci.yaml)

Only2FA is a free and open source macOS 2FA authenticator application.

Manage any number of websites / issuers by pasting in a given base32 secret
or `otpauth://` URL. Keeps secrets safe in your Apple Keychain.

No Ads. No purchases. No telemetry.

Built with SwiftUI, AppKit, CryptoKit, and the Security framework.
Zero third-party dependencies.

## Features

- Supports TOTP (RFC 6238) with SHA-1, SHA-256, and SHA-512, 6-8 digits
- Create account by pasting a Base32 token; `otpauth://` URLs also work
- Live updating codes with countdown ring
- Click a row to copy the 6-8 digit code
- Secrets stored in your Apple login Keychain

## Requirements

- macOS 15 or newer
- Swift 6.4 toolchain (Command Line Tools are sufficient)
- [just](https://github.com/casey/just) Command Runner
- Go (only for `just init`, used by the website preview)

## Build and run

```sh
just run       # build the .app bundle and launch it
just tests     # run the unit tests
just build     # compile the executable
just bundle    # assemble .build/Only2FA.app
just icon      # regenerate the app icon
just init      # install local tools
```

Keychain trust is tied to the app's code signature. Without a stable identity,
macOS may ask for access after each rebuild. Create the local self-signed
code-signing identity once:

```sh
just cert
```

`just bundle` then signs with `Only2FA Dev`, so Keychain trust survives
rebuilds. Without it, the bundle falls back to ad-hoc signing.

## Data

- Metadata: `~/Library/Application Support/Only2FA/accounts.json`
- Secrets: one generic-password item in the login Keychain
  (`service=net.cattlecloud.only2fa`, `account=vault`)

```sh
just reset           # remove local metadata
just keychain-reset  # remove the Keychain vault (prompts for access)
just reveal          # open the data folder in Finder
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

