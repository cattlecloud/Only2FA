# Only2FA for Linux

A native GTK 4 implementation of Only2FA for Linux desktops, packaged for Debian,
Ubuntu, Snap, and Flatpak.

It supports the same core workflow as the macOS application: paste a Base32 setup
key or an `otpauth://` link, see live TOTP codes with a countdown ring, click an
account to copy its code, and delete accounts with confirmation. Accounts are
stored in the desktop keyring rather than in an application file.

## Requirements

- Ubuntu 24.04 LTS or newer, or Debian 13 or newer
- GTK 4.14+, libadwaita 1.5+, libsecret 0.20+, OpenSSL 3
- A running Secret Service provider such as GNOME Keyring, normally unlocked
  when you sign in
- `just`, CMake, Ninja, and a C++20 compiler for building

The app has no fallback plaintext store. If the Secret Service is unavailable or
the keyring stays locked, it shows an error and a **Try Again** action.

## Build and run

From this `Linux/` directory:

```sh
just deps      # one-time install of build packages via apt (uses sudo)
just run       # configure, compile, and launch the app
```

`just deps` installs packages with `apt-get`; it is the only target that needs
elevated privileges. Everything else works from a normal user account.

Other targets:

```sh
just test      # unit tests; no display or keyring needed
just check     # tests plus desktop-file and AppStream validation
just build     # compile a debug build without launching
just release   # compile an optimized release build
just deb       # build a Debian package in dist/
just clean     # remove build output
```

All build output stays in `build/` under this directory, and packages are
written to `dist/`. The Justfile is self-contained and does not depend on the
repository's top-level Justfile.

## Packaging

`just deb [version]` builds `dist/only2fa_<version>_<arch>.deb` and a matching
`.sha256` checksum. The version defaults to the CMake project version.

`snap/snapcraft.yaml` defines a strict, GNOME-extension snap based on `core24`.
From this `Linux/` directory, `snapcraft pack --destructive-mode` builds a
`.snap` package. The snap declares the `password-manager-service` plug so it can
reach the desktop keyring; connect it manually after a local install if it is not
already connected:

```sh
sudo snap connect only2fa:password-manager-service
```

`flatpak/net.cattlecloud.only2fa.yaml` builds a Flatpak using the GNOME 50
runtime and SDK. Install those and `flatpak-builder`, then build and run it
locally from this `Linux/` directory:

```sh
flatpak remote-add --user --if-not-exists flathub \
  https://flathub.org/repo/flathub.flatpakrepo
flatpak install --user flathub org.gnome.Platform//50 org.gnome.Sdk//50
flatpak-builder --user --install --force-clean --default-branch=stable \
  build/flatpak flatpak/net.cattlecloud.only2fa.yaml
flatpak run net.cattlecloud.only2fa
```

The Flatpak grants only display, shared IPC, DRI rendering, and the
`org.freedesktop.secrets` D-Bus name. To produce a single-file bundle:

```sh
mkdir -p dist
flatpak-builder --user --force-clean --default-branch=stable \
  --repo=build/flatpak-repo build/flatpak-build \
  flatpak/net.cattlecloud.only2fa.yaml
flatpak build-bundle \
  --runtime-repo=https://flathub.org/repo/flathub.flatpakrepo \
  build/flatpak-repo dist/only2fa_<version>_<arch>.flatpak \
  net.cattlecloud.only2fa stable
```

Tagged releases are built and published by
`.github/workflows/release-linux.yaml` on Ubuntu 24.04 runners for `amd64` and
`arm64`. The workflow runs the checks and tests, builds the Debian packages with
`just deb`, and builds the snaps and Flatpaks in separate jobs. The unsigned
`.deb`, `.snap`, and `.flatpak` files, with matching checksums, are uploaded as
workflow artifacts and attached to the GitHub Release for the tag. The `.snap`
files are intended to be uploaded manually to the Snap Store dashboard; the
`.flatpak` bundles are single-file bundles for manual installation and
distribution, not automatic Flathub submissions.

## Using the app

- Click the brass **+** button or press **Ctrl+N** to add an account.
- Pasting a valid setup key or link from the clipboard pre-populates the add
  dialog automatically. **Paste** reads the clipboard again on demand.
- A bare Base32 key, an `otpauth://totp/...` link, or a link with issuer, SHA-1,
  SHA-256, SHA-512, 6–8 digits, and a 1–600 second period is accepted.
- Click an account row, its copy button, or focus the row and press **Enter** or
  **Space** to copy the raw code (without the display space). A green checkmark
  confirms the copy for about a second.
- Hover a row to reveal its delete button, or right-click a row for **Copy Code**
  and **Delete Account**. Delete always asks for confirmation.
- **Ctrl+Q** quits. The three-dot menu contains About, License, Website, and Quit.
  **Esc** closes dialogs.

Codes use the system wall clock and update at each period boundary. They remain
correct even if the window is minimized; the next timer tick refreshes the row
when it is shown again.

## Look and layout

The palette, measurements, and hierarchy follow the macOS app: warm dark-roast
surfaces, cream text, brass accent, a 480×560 default window (420×360 minimum), a
48-pixel header, 64-pixel rounded account cards, the empty-state key emblem, and
the 34-pixel lock footer.

The interface is forced dark, like the macOS app, using libadwaita's style
manager. GTK does not expose portable backdrop blur across GNOME, KDE, X11, and
Wayland, so the glass look is reproduced with opaque-enough warm gradients,
translucent fills, fine borders, highlights, and shadows. Text stays legible over
bright wallpapers, and the dialog and card depth are preserved.

Linux-specific differences are deliberate:

- The app menu lives in the header bar instead of a global menu bar.
- Add and confirmation dialogs float over the window rather than dropping as a
  macOS sheet.
- The clipboard shortcut uses **Ctrl** instead of **Command**.
- Copy and empty-state wording refers to the system keyring, not iCloud Keychain.
- No account data is synchronized between machines.

## Data and security

Each account is one item in the user's default Secret Service collection, which
is normally GNOME Keyring's login collection.

- The visible item label is always `Only2FA`.
- The stored attributes are the service (`net.cattlecloud.only2fa`), the account
  UUID, and libsecret's schema marker. Issuers, account names, and secrets are
  inside the encrypted secret payload, not in keyring attributes.
- The payload is a versioned, deterministic GLib `GVariant` tuple containing the
  account fields and normalized Base32 secret.
- Items that are unreadable or use a newer payload version are ignored and left
  untouched. Nothing under the app's service is deleted just because this
  version cannot decode it.
- The app keeps no local metadata file or cache. Adding and deleting are
  asynchronous libsecret operations; adding uses one keyring item, so there is no
  multi-item transaction to recover. Deleting removes that item.
- Inside a Flatpak, libsecret normally uses the Secret portal and keeps its store
  in the app's private Flatpak data directory rather than the host keyring. Where
  the portal backend is unavailable, it falls back to the host Secret Service over
  the granted `org.freedesktop.secrets` D-Bus name. Accounts are therefore not
  shared between Flatpak and native or Snap installations.
- Duplicate setup secrets are rejected.
- Setup keys, generated codes, and pasted links are never logged. The temporary
  encoded payload is wiped after it is handed to libsecret, and decoded HMAC keys
  are wiped when code generation finishes. Decoded secrets, displayed codes, and
  clipboard contents necessarily remain in process or desktop memory while in
  use, and GTK's clipboard ownership cannot be zeroed by this app.

This is intentionally simpler than the macOS append-only vault log. That log
exists for safe conflicts between independently syncing iCloud Keychain items.
There is no Linux sync transport here, and a single Secret Service item is
already atomic to create or remove.

The clipboard is only read when the add dialog opens (to prefill a valid setup
key/link), when **Paste** is pressed, or as part of an explicit copy. Links open
through GTK's URI launcher, not through shell commands.

## Source layout

```text
Linux/
  Justfile                 local build/run/test/package targets
  CMakeLists.txt           C++20 build and install rules
  only2fa.gresource.xml    bundled stylesheet, icons, and license
  src/core/                accounts, Base32, TOTP, otpauth parsing, store, codec
  src/storage/             asynchronous Secret Service backend
  src/ui/                  GTK 4 / libadwaita widgets and application
  data/                    stylesheet, symbolic icons, app icon, desktop metadata
  packaging/               Debian copyright file
  snap/                    Snapcraft configuration for the core24 GNOME snap
  flatpak/                 Flatpak manifest for the GNOME 50 runtime
  tests/                   GoogleTest unit tests
  LICENSE                  BSD-3-Clause license bundled into the app
```

`src/core` has no GTK dependency and is tested in isolation. The UI talks to
`AccountStore`, which projects the keyring contents and applies successful
mutations. `SecretServiceBackend` is the only code that knows about libsecret.

Unit tests cover Base32 vectors, RFC 6238 vectors for all three algorithms,
custom periods, countdown boundaries, `otpauth://` parsing and errors, account
formatting, payload round-trips and corruption handling, and store behavior
against an in-memory backend. Keyring integration and the visual layout are
verified manually against a live Secret Service provider because both require a
desktop session.

## Not included yet

Importing accounts from macOS, QR-code scanning, account editing, and
synchronization are not part of this implementation.

## License

BSD-3-Clause. See [LICENSE](LICENSE).
