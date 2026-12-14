// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import SwiftUI

/// The OnlyLogins palette: dark roast, cream ink, brass accent.
enum Theme {
    static let background = Color(hex: 0x16120c)
    static let surface = Color(hex: 0x1f1a13)
    static let surfaceRaised = Color(hex: 0x292217)
    static let input = Color(hex: 0x100d09)
    static let text = Color(hex: 0xf0e6d2)
    static let textMuted = Color(hex: 0xb8a98f)
    static let primary = Color(hex: 0xe0a04a)
    static let primaryHover = Color(hex: 0xefb463)
    static let primaryInk = Color(hex: 0x1a140b)
    static let brandAccent = Color(hex: 0xd68a2c)
    static let danger = Color(hex: 0xe58a70)
    static let success = Color(hex: 0x8fb08f)
    static let border = Color(hex: 0x3d3427)
    static let borderStrong = Color(hex: 0x857258)
}

extension Color {
    init(hex: UInt32, opacity: Double = 1) {
        self.init(
            .sRGB,
            red: Double((hex >> 16) & 0xff) / 255,
            green: Double((hex >> 8) & 0xff) / 255,
            blue: Double(hex & 0xff) / 255,
            opacity: opacity
        )
    }
}
