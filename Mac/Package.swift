// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

// swift-tools-version: 6.2
import PackageDescription

let package = Package(
    name: "Only2FA",
    platforms: [.macOS(.v15)],
    products: [
        .executable(name: "Only2FA", targets: ["Only2FA"]),
    ],
    targets: [
        .target(name: "Only2FACore"),
        .executableTarget(
            name: "Only2FA",
            dependencies: ["Only2FACore"],
            swiftSettings: [
                .defaultIsolation(MainActor.self),
            ]
        ),
        .testTarget(
            name: "Only2FATests",
            dependencies: ["Only2FACore"]
        ),
    ]
)
