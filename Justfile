# Copyright (c) 2026 CattleCloud LLC
# SPDX-License-Identifier: AGPL-3.0

set shell := ["bash", "-u", "-c"]

app := ".build/Only2FA.app"

# code signing identity; create once with `just cert`
identity := env("CODESIGN_IDENTITY", "Only2FA Dev")

# Swift Testing's macro plugin lives beside the toolchain; CLT does not put it
# on the default search path the way Xcode does, so point the compiler at it.
export swift_plugins := `d=$(dirname "$(xcrun --find swift)")/../lib/swift/host; if [ -d "$d/plugins/testing" ]; then (cd "$d/plugins/testing" && pwd -P); else (cd "$d/plugins" && pwd -P); fi`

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

# compile the executable (release)
[group('build')]
release:
    swift build -c release

# run the test suite
[group('build')]
tests:
    swift test -Xswiftc -plugin-path -Xswiftc {{swift_plugins}}

# remove build artifacts
[group('build')]
clean:
    rm -rf .build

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
