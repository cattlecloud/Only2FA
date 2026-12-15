# Only2FA

[![License: BSD 3-Clause](https://img.shields.io/badge/License-BSD%203--Clause-a56612.svg?style=flat-square&labelColor=1f1a13)](LICENSE)
[![Latest Tag](https://img.shields.io/github/v/tag/cattlecloud/Only2FA?style=flat-square&labelColor=1f1a13&color=a56612&label=Latest%20Tag)](https://github.com/cattlecloud/Only2FA/tags)
[![Run CI Tests](https://img.shields.io/github/actions/workflow/status/cattlecloud/Only2FA/ci.yaml?style=flat-square&labelColor=1f1a13&label=Run%20CI%20Tests&logo=github&color=a56612)](https://github.com/cattlecloud/Only2FA/actions/workflows/ci.yaml)

Only2FA is a free and open source two-factor authenticator application for macOS
and Linux.

Manage any number of websites / issuers by pasting a setup key or setup link.
Codes update live with a countdown ring, and clicking an account copies its
current code. Each platform stores accounts and secrets in its native keyring.

No ads. No purchases. No telemetry.

## Features

- Supports TOTP (RFC 6238) with SHA-1, SHA-256, and SHA-512, 6–8 digits
- Create accounts by pasting a setup key or setup link
- Live updating codes with a countdown ring
- Click an account to copy its code, with copy and delete actions on hover and in
  a context menu
- Accounts and secrets stored in the platform keyring
- Delete confirmation and duplicate-account protection
- No ads, purchases, or telemetry

## Platforms

| Platform | Requirements | Interface and storage | Guide |
| --- | --- | --- | --- |
| macOS | macOS 15 or newer; iCloud Keychain enabled to sync between Macs | SwiftUI, AppKit, CryptoKit, and the Security framework. Accounts and secrets live in Apple Keychain and sync through iCloud Keychain. | [Mac/README.md](Mac/README.md) |
| Linux | Ubuntu 24.04 LTS or newer, or Debian 13 or newer; a Secret Service provider such as GNOME Keyring | GTK 4, libadwaita, and C++20. Accounts and secrets live in the desktop keyring and stay local to that computer. | [Linux/README.md](Linux/README.md) |

Each platform is self-contained under its directory, with its own build
instructions and `Justfile`. Both versions support the same setup flow and TOTP
formats, and each provides a native application with a look and feel tailored to
its desktop.

## Repository layout

```text
.
├── Mac/          macOS app, tests, packaging, and Justfile
├── Linux/        Linux app, tests, assets, and Justfile
├── website/      static onlylogins.net/only2fa website assets
├── .github/      CI and release workflows
├── Justfile      shared website preview helpers
└── LICENSE       BSD-3-Clause license
```

## Website preview

The root `Justfile` contains only the shared website helpers:

```sh
just init      # one-time install of just-files into .bin/
just site      # preview the site at http://localhost:8000/only2fa/
```

See [website/README.md](website/README.md) for details.

## Open Source

The `Only2FA` application is brought to you by [CattleCloud LLC](https://cattlecloud.net)
as part of the [OnlyLogins](https://onlylogins.net) project. The continuing
development and availability of these open source projects is made possible by
community member contributions from people like you.

## License

BSD-3-Clause. See [LICENSE](LICENSE).
