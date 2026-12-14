# Copyright (c) 2026 CattleCloud LLC
# SPDX-License-Identifier: BSD-3-Clause

set shell := ["bash", "-u", "-c"]

# export environment variables
export GOBIN := `echo $PWD/.bin`

app := ".build/Only2FA.app"

# code signing identity; create once with `just cert`
identity := env("CODESIGN_IDENTITY", "Only2FA Dev")

# Swift Testing's macro plugin lives beside the toolchain; CLT does not put it
# on the default search path the way Xcode does, so point the compiler at it.
export swift_plugins := `d=$(dirname "$(xcrun --find swift)")/../lib/swift/host; \
    if [ -d "$d/plugins/testing" ]; then \
        (cd "$d/plugins/testing" && pwd -P); \
    else \
        (cd "$d/plugins" && pwd -P); \
    fi`

# print available commands
[private]
default:
    @just --list

# build the .app bundle and launch it
[group('build')]
run: bundle
    open "{{app}}"

# compile the executable (debug)
[group('build')]
build:
    swift build

# assemble and sign the .app bundle (debug)
[group('build')]
bundle: build
    #!/bin/sh -eu
    [ -f "packaging/Only2FA.icns" ] || just icon
    rm -rf "{{app}}"
    mkdir -p "{{app}}/Contents/MacOS" "{{app}}/Contents/Resources"
    cp ".build/debug/Only2FA" "{{app}}/Contents/MacOS/Only2FA"
    cp "packaging/Info.plist" "{{app}}/Contents/Info.plist"
    cp "packaging/Only2FA.icns" "{{app}}/Contents/Resources/Only2FA.icns"
    cp "LICENSE" "{{app}}/Contents/Resources/LICENSE"

    if security find-identity -p codesigning | grep -qF "\"{{identity}}\""; then
        codesign --force --sign "{{identity}}" --identifier net.cattlecloud.only2fa "{{app}}"
        echo "built {{app}} (signed with {{identity}})"
    else
        codesign --force --sign - "{{app}}"
        echo "built {{app}} (ad-hoc; run 'just cert' for a stable identity)"
    fi

# create the local self-signed code-signing identity (one time)
[group('build')]
cert:
    #!/usr/bin/env bash
    set -eu
    identity="{{identity}}"

    if security find-identity -p codesigning | grep -qF "\"$identity\""; then
        echo "identity '$identity' already exists"
        exit 0
    fi

    tmp="$(mktemp -d)"
    trap 'rm -rf "$tmp"' EXIT

    cat > "$tmp/openssl.cnf" <<EOF
    [req]
    distinguished_name = dn
    x509_extensions = v3_req
    prompt = no
    [dn]
    CN = $identity
    [v3_req]
    basicConstraints = critical,CA:false
    keyUsage = critical,digitalSignature
    extendedKeyUsage = codeSigning
    subjectKeyIdentifier = hash
    authorityKeyIdentifier = keyid
    EOF

    openssl req -x509 -newkey rsa:2048 -sha256 -days 3650 -nodes \
        -keyout "$tmp/key.pem" -out "$tmp/cert.pem" \
        -config "$tmp/openssl.cnf"

    openssl pkcs12 -export -legacy -inkey "$tmp/key.pem" -in "$tmp/cert.pem" \
        -out "$tmp/identity.p12" -name "$identity" -passout pass:only2fa-temp

    security import "$tmp/identity.p12" \
        -k "$HOME/Library/Keychains/login.keychain-db" \
        -P only2fa-temp -T /usr/bin/codesign

    echo "created code-signing identity '$identity'"
    security find-identity -p codesigning | grep -F "$identity" || true

# draw the app icon and convert the iconset to .icns
[group('build')]
icon:
    #!/bin/sh -eu
    rm -rf ".build/Only2FA.iconset"
    swift packaging/make-icon.swift ".build/Only2FA.iconset"
    iconutil -c icns ".build/Only2FA.iconset" -o "packaging/Only2FA.icns"
    echo "wrote packaging/Only2FA.icns"

# install local development tools
[group('build')]
init:
    go install github.com/shoenig/just-files@v0.1.5

# preview the static website
[group('web')]
site port="8000":
    @echo "open http://localhost:{{ port }}/only2fa/"
    PORT={{ port }} $GOBIN/just-files "/only2fa/:{{ justfile_directory() }}/website"

# compile the executable (release)
[group('build')]
release:
    swift build -c release

# build a universal, version-stamped app image (unsigned)
[group('deploy')]
stage version build="0":
    #!/usr/bin/env bash
    set -euo pipefail
    version="{{ version }}"
    build="{{ build }}"
    version="${version#v}"
    if [ "$build" = "0" ]; then
        build="$(date -u +%Y%m%d%H%M%S)"
    fi
    if ! [[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
        echo "version must look like 1.2.3 (got '$version')" >&2
        exit 1
    fi

    rm -rf dist
    mkdir -p "dist/Only2FA.app/Contents/MacOS" "dist/Only2FA.app/Contents/Resources"

    swift build -c release --triple arm64-apple-macosx15.0 --scratch-path .build/release-arm64
    swift build -c release --triple x86_64-apple-macosx15.0 --scratch-path .build/release-x86_64

    arm="$(swift build -c release --triple arm64-apple-macosx15.0 --scratch-path .build/release-arm64 --show-bin-path)"
    x86="$(swift build -c release --triple x86_64-apple-macosx15.0 --scratch-path .build/release-x86_64 --show-bin-path)"

    lipo -create "$arm/Only2FA" "$x86/Only2FA" -output "dist/Only2FA.app/Contents/MacOS/Only2FA"

    cp packaging/Info.plist "dist/Only2FA.app/Contents/Info.plist"
    [ -f packaging/Only2FA.icns ] || just icon
    cp packaging/Only2FA.icns "dist/Only2FA.app/Contents/Resources/Only2FA.icns"
    cp LICENSE "dist/Only2FA.app/Contents/Resources/LICENSE"

    plutil -replace CFBundleShortVersionString -string "$version" "dist/Only2FA.app/Contents/Info.plist"
    plutil -replace CFBundleVersion -string "$build" "dist/Only2FA.app/Contents/Info.plist"

    plutil -lint "dist/Only2FA.app/Contents/Info.plist"
    lipo -info "dist/Only2FA.app/Contents/MacOS/Only2FA"
    echo "staged dist/Only2FA.app (version $version, build $build)"

# build, sign, and package a Mac App Store installer
[group('deploy')]
artifact version build="0": (stage version build)
    #!/usr/bin/env bash
    set -euo pipefail
    version="{{ version }}"
    version="${version#v}"
    app="dist/Only2FA.app"
    pkg="dist/Only2FA-${version}.pkg"

    team="${APPLE_TEAM_ID:-}"
    profile="${MAS_PROVISIONING_PROFILE:-}"
    app_identity="${APP_SIGN_IDENTITY:-}"
    installer_identity="${INSTALLER_SIGN_IDENTITY:-}"

    if [ -z "$team" ]; then
        echo "APPLE_TEAM_ID is required" >&2
        exit 1
    fi
    if [ -z "$profile" ] || [ ! -f "$profile" ]; then
        echo "MAS_PROVISIONING_PROFILE must point to a .provisionprofile file" >&2
        exit 1
    fi
    if [ -z "$app_identity" ]; then
        echo "APP_SIGN_IDENTITY is required (for example 'Apple Distribution: ...')" >&2
        exit 1
    fi
    if [ -z "$installer_identity" ]; then
        echo "INSTALLER_SIGN_IDENTITY is required (for example 'Mac Installer Distribution: ...')" >&2
        exit 1
    fi

    cp "$profile" "$app/Contents/embedded.provisionprofile"

    entitlements="$(mktemp -t only2fa-entitlements)"
    trap 'rm -f "$entitlements"' EXIT

    cat > "$entitlements" <<EOF
    <?xml version="1.0" encoding="UTF-8"?>
    <!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
    <plist version="1.0">
    <dict>
        <key>com.apple.application-identifier</key>
        <string>${team}.net.cattlecloud.only2fa</string>
        <key>com.apple.developer.team-identifier</key>
        <string>${team}</string>
        <key>com.apple.security.app-sandbox</key>
        <true/>
    </dict>
    </plist>
    EOF

    codesign --force --options runtime --timestamp \
        --entitlements "$entitlements" \
        --sign "$app_identity" \
        "$app"

    codesign --verify --deep --strict --verbose=2 "$app"

    productbuild --component "$app" /Applications --sign "$installer_identity" "$pkg"
    pkgutil --check-signature "$pkg"
    shasum -a 256 "$pkg" > "$pkg.sha256"

    echo "created $pkg"

# run the test suite
[group('build')]
tests:
    swift test -Xswiftc -plugin-path -Xswiftc {{swift_plugins}}

# remove build artifacts
[group('build')]
clean:
    rm -rf .build dist

# delete local account metadata
[group('data')]
reset:
    rm -rf "$HOME/Library/Application Support/Only2FA"

# delete every Only2FA keychain item, including secrets (prompts for access)
[group('data')]
keychain-reset:
    #!/bin/sh -eu
    found=0
    while security find-generic-password -s net.cattlecloud.only2fa >/dev/null 2>&1; do
        security delete-generic-password -s net.cattlecloud.only2fa >/dev/null
        found=1
    done
    if [ "$found" -eq 1 ]; then
        echo "removed Only2FA keychain items"
    else
        echo "no Only2FA keychain items"
    fi

# open the data folder in Finder
[group('data')]
reveal:
    open "$HOME/Library/Application Support/Only2FA"
