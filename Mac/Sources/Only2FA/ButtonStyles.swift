// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import SwiftUI

struct BrassButtonStyle: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View {
        if #available(macOS 26.0, *) {
            configuration.label
                .font(.system(size: 13, weight: .semibold))
                .foregroundStyle(Theme.primaryInk)
                .padding(.horizontal, 16)
                .frame(height: 32)
                .glassEffect(
                    .regular.tint(Theme.primary.opacity(0.92)).interactive(),
                    in: RoundedRectangle(cornerRadius: 10, style: .continuous)
                )
                .opacity(configuration.isPressed ? 0.82 : 1)
        } else {
            configuration.label
                .font(.system(size: 13, weight: .semibold))
                .foregroundStyle(Theme.primaryInk)
                .padding(.horizontal, 16)
                .frame(height: 32)
                .background {
                    RoundedRectangle(cornerRadius: 10, style: .continuous)
                        .fill(Theme.brassGradient)
                }
                .overlay {
                    RoundedRectangle(cornerRadius: 10, style: .continuous)
                        .strokeBorder(Color.white.opacity(0.28), lineWidth: 1)
                }
                .shadow(color: Theme.primary.opacity(0.25), radius: 8, y: 2)
                .opacity(configuration.isPressed ? 0.82 : 1)
        }
    }
}

struct CircleButtonStyle: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View {
        if #available(macOS 26.0, *) {
            configuration.label
                .font(.system(size: 12, weight: .bold))
                .foregroundStyle(Theme.primaryInk)
                .frame(width: 28, height: 28)
                .contentShape(Circle())
                .glassEffect(
                    .regular.tint(Theme.primary.opacity(0.9)).interactive(),
                    in: Circle()
                )
                .opacity(configuration.isPressed ? 0.82 : 1)
        } else {
            configuration.label
                .font(.system(size: 12, weight: .bold))
                .foregroundStyle(Theme.primaryInk)
                .frame(width: 28, height: 28)
                .contentShape(Circle())
                .background {
                    Circle().fill(Theme.brassGradient)
                }
                .overlay {
                    Circle().strokeBorder(Color.white.opacity(0.28), lineWidth: 1)
                }
                .shadow(color: Theme.primary.opacity(0.25), radius: 6, y: 2)
                .opacity(configuration.isPressed ? 0.82 : 1)
        }
    }
}

struct QuietButtonStyle: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View {
        if #available(macOS 26.0, *) {
            configuration.label
                .font(.system(size: 13, weight: .semibold))
                .foregroundStyle(configuration.isPressed ? Theme.primary : Theme.text)
                .padding(.horizontal, 16)
                .frame(height: 32)
                .glassEffect(
                    .regular.interactive(),
                    in: RoundedRectangle(cornerRadius: 10, style: .continuous)
                )
                .opacity(configuration.isPressed ? 0.82 : 1)
        } else {
            configuration.label
                .font(.system(size: 13, weight: .semibold))
                .foregroundStyle(configuration.isPressed ? Theme.primary : Theme.text)
                .padding(.horizontal, 16)
                .frame(height: 32)
                .background {
                    RoundedRectangle(cornerRadius: 10, style: .continuous)
                        .fill(configuration.isPressed ? Theme.surfaceRaised : Theme.surface)
                }
                .overlay {
                    RoundedRectangle(cornerRadius: 10, style: .continuous)
                        .strokeBorder(Theme.borderStrong, lineWidth: 1)
                }
                .opacity(configuration.isPressed ? 0.82 : 1)
        }
    }
}
