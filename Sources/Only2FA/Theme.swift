// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import SwiftUI

/// The OnlyLogins palette: smoked glass over dark roast, cream ink, brass accent.
enum Theme {
    /// Opaque fallbacks for Reduce Transparency and platforms without vibrancy.
    static let background = Color(hex: 0x16120c)
    static let opaqueSurface = Color(hex: 0x1f1a13)
    static let opaqueSurfaceRaised = Color(hex: 0x292217)
    static let opaqueInput = Color(hex: 0x100d09)

    /// Translucent chrome. These sit over the window's behind-window material
    /// rather than hiding it behind flat fills.
    static let surface = Color.white.opacity(0.045)
    static let surfaceRaised = Color.white.opacity(0.085)
    static let hoverFill = Color.white.opacity(0.075)
    static let input = Color.black.opacity(0.24)
    static let glassTint = Color(hex: 0x1c1610, opacity: 0.22)

    /// Warm window tint. Dark enough to keep cream text legible over bright
    /// desktops while still letting the wallpaper read through.
    static let windowTintTop = Color(hex: 0x1a1510, opacity: 0.80)
    static let windowTintBottom = Color(hex: 0x0d0a07, opacity: 0.68)

    static let text = Color(hex: 0xf0e6d2)
    static let textMuted = Color(hex: 0xb8a98f)
    static let primary = Color(hex: 0xe0a04a)
    static let primaryHover = Color(hex: 0xefb463)
    static let primaryInk = Color(hex: 0x1a140b)
    static let brandAccent = Color(hex: 0xd68a2c)
    static let danger = Color(hex: 0xe58a70)
    static let success = Color(hex: 0x8fb08f)

    /// Hairlines, highlights, and depth.
    static let border = Color.white.opacity(0.075)
    static let borderStrong = Color.white.opacity(0.18)
    static let hairline = Color.white.opacity(0.055)
    static let highlight = Color.white.opacity(0.16)
    static let shadow = Color.black.opacity(0.38)
    static let glow = Color(hex: 0xe0a04a, opacity: 0.32)

    /// Shared gradients so every glass edge catches the light the same way.
    static var cardStroke: LinearGradient {
        LinearGradient(
            colors: [highlight, border],
            startPoint: .top,
            endPoint: .bottom
        )
    }

    static var brassGradient: LinearGradient {
        LinearGradient(
            colors: [primaryHover, primary],
            startPoint: .top,
            endPoint: .bottom
        )
    }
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
