// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import AppKit
import SwiftUI

/// Behind-window vibrancy with a warm, dark tint so the palette survives
/// bright desktops and light wallpapers.
struct WindowGlassBackground: View {
    @Environment(\.accessibilityReduceTransparency) private var reduceTransparency

    var body: some View {
        if reduceTransparency {
            Theme.background
        } else {
            ZStack {
                VisualEffectView(material: .underWindowBackground, blending: .behindWindow)

                LinearGradient(
                    colors: [Theme.windowTintTop, Theme.windowTintBottom],
                    startPoint: .top,
                    endPoint: .bottom
                )

                RadialGradient(
                    colors: [Theme.primary.opacity(0.07), .clear],
                    center: .topLeading,
                    startRadius: 0,
                    endRadius: 560
                )
            }
            .ignoresSafeArea()
        }
    }
}

/// Makes the hosting window transparent so `WindowGlassBackground` can blend
/// with the desktop, and drops the title bar's opaque backing.
struct WindowConfigurator: NSViewRepresentable {
    func makeNSView(context: Context) -> NSView {
        let view = WindowProbeView()
        view.onWindow = configure
        return view
    }

    func updateNSView(_ view: NSView, context: Context) {
        if let window = view.window {
            configure(window)
        }
    }

    private func configure(_ window: NSWindow) {
        var changed = false

        if window.isOpaque {
            window.isOpaque = false
            changed = true
        }
        if window.backgroundColor.alphaComponent != 0 {
            window.backgroundColor = .clear
            changed = true
        }
        if !window.titlebarAppearsTransparent {
            window.titlebarAppearsTransparent = true
            changed = true
        }
        if changed {
            window.invalidateShadow()
        }
    }
}

private final class WindowProbeView: NSView {
    var onWindow: ((NSWindow) -> Void)?

    override func viewDidMoveToWindow() {
        super.viewDidMoveToWindow()
        if let window {
            onWindow?(window)
        }
    }
}

private struct VisualEffectView: NSViewRepresentable {
    let material: NSVisualEffectView.Material
    let blending: NSVisualEffectView.BlendingMode

    func makeNSView(context: Context) -> NSVisualEffectView {
        let view = NSVisualEffectView()
        view.material = material
        view.blendingMode = blending
        view.state = .followsWindowActiveState
        view.isEmphasized = false
        return view
    }

    func updateNSView(_ view: NSVisualEffectView, context: Context) {
        view.material = material
        view.blendingMode = blending
    }
}

// MARK: - Glass surfaces

private struct GlassCardModifier: ViewModifier {
    let cornerRadius: CGFloat
    let isHovered: Bool

    @Environment(\.accessibilityReduceTransparency) private var reduceTransparency

    func body(content: Content) -> some View {
        let shape = RoundedRectangle(cornerRadius: cornerRadius, style: .continuous)

        content
            .background {
                shape.fill(fill)
            }
            .overlay {
                shape.strokeBorder(Theme.cardStroke, lineWidth: 1)
            }
            .shadow(
                color: Theme.shadow.opacity(isHovered ? 0.45 : 0.28),
                radius: isHovered ? 10 : 6,
                y: isHovered ? 4 : 2
            )
    }

    private var fill: Color {
        if reduceTransparency {
            return isHovered ? Theme.opaqueSurfaceRaised : Theme.opaqueSurface
        }
        return isHovered ? Theme.hoverFill : Theme.surface
    }
}

/// A translucent card that lets the window's vibrancy show through.
struct GlassChromeModifier: ViewModifier {
    func body(content: Content) -> some View {
        content.background {
            ZStack {
                Rectangle().fill(.ultraThinMaterial)
                Rectangle().fill(Theme.glassTint)
            }
        }
    }
}

extension View {
    func glassCard(cornerRadius: CGFloat = 10, isHovered: Bool = false) -> some View {
        modifier(GlassCardModifier(cornerRadius: cornerRadius, isHovered: isHovered))
    }

    func glassChrome() -> some View {
        modifier(GlassChromeModifier())
    }
}
