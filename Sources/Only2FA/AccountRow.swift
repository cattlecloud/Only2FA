// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import AppKit
import Only2FACore
import SwiftUI

struct AccountRow: View {
    let account: Account
    let model: AppModel
    let onRequestDelete: () -> Void

    var body: some View {
        TimelineView(.periodic(from: .now, by: 1)) { context in
            content(at: context.date)
        }
        .glassCard(cornerRadius: 11, isHovered: isHovering)
        .animation(.easeOut(duration: 0.15), value: isHovering)
        .contextMenu {
            Button("Copy Code") { copyCode() }
            Divider()
            Button("Delete Account", role: .destructive, action: onRequestDelete)
        }
    }

    private var isHovering: Bool {
        model.hoveredAccountID == account.id
    }

    private var copied: Bool {
        model.copiedAccountID == account.id
    }

    private func content(at date: Date) -> some View {
        let code = (try? TOTP.code(for: account, at: date)) ?? "••• •••"
        let remaining = TOTP.secondsRemaining(period: account.period, at: date)
        let progress = Double(remaining) / Double(max(account.period, 1))

        return HStack(spacing: 12) {
            VStack(alignment: .leading, spacing: 3) {
                Text(account.title.isEmpty ? "Account" : account.title)
                    .font(.system(size: 14, weight: .semibold))
                    .foregroundStyle(Theme.text)
                    .lineLimit(1)

                if !account.subtitle.isEmpty {
                    Text(account.subtitle)
                        .font(.system(size: 11))
                        .foregroundStyle(Theme.textMuted)
                        .lineLimit(1)
                }
            }

            Spacer(minLength: 8)

            Text(format(code))
                .font(.system(size: 21, weight: .semibold, design: .monospaced))
                .foregroundStyle(Theme.primary)
                .monospacedDigit()
                .shadow(color: Theme.glow, radius: 7)

            ring(progress: progress, remaining: remaining)

            Button {
                copyCode()
            } label: {
                Image(systemName: copied ? "checkmark" : "doc.on.doc")
                    .font(.system(size: 11, weight: .semibold))
                    .foregroundStyle(copied ? Theme.success : Theme.textMuted)
                    .frame(width: 22, height: 22)
                    .background {
                        Circle().fill(isHovering ? Theme.hoverFill : Color.clear)
                    }
                    .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .help("Copy code")

            Button(action: onRequestDelete) {
                Image(systemName: "trash")
                    .font(.system(size: 11, weight: .semibold))
                    .foregroundStyle(Theme.textMuted)
                    .frame(width: 22, height: 22)
                    .background {
                        Circle().fill(isHovering ? Theme.hoverFill : Color.clear)
                    }
                    .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .help("Delete account")
            .opacity(isHovering ? 1 : 0)
            .allowsHitTesting(isHovering)
        }
        .padding(.horizontal, 14)
        .frame(height: 64)
        .frame(maxWidth: .infinity, alignment: .leading)
        .contentShape(Rectangle())
        .onHover { hovering in
            if hovering {
                model.hoveredAccountID = account.id
            } else if model.hoveredAccountID == account.id {
                model.hoveredAccountID = nil
            }
        }
        .onTapGesture { copyCode() }
    }

    private func ring(progress: Double, remaining: Int) -> some View {
        ZStack {
            Circle()
                .stroke(Theme.border, lineWidth: 2)

            Circle()
                .trim(from: 0, to: CGFloat(max(progress, 0.001)))
                .stroke(
                    remaining <= 5 ? Theme.danger : Theme.primary,
                    style: StrokeStyle(lineWidth: 2, lineCap: .round)
                )
                .rotationEffect(.degrees(-90))

            Text("\(remaining)")
                .font(.system(size: 9, weight: .semibold, design: .monospaced))
                .foregroundStyle(Theme.textMuted)
                .monospacedDigit()
        }
        .frame(width: 26, height: 26)
    }

    private func format(_ code: String) -> String {
        guard code.count >= 6 else { return code }
        let middle = code.index(code.startIndex, offsetBy: code.count / 2)
        return "\(code[..<middle]) \(code[middle...])"
    }

    private func copyCode() {
        guard let code = try? TOTP.code(for: account) else { return }

        let pasteboard = NSPasteboard.general
        pasteboard.clearContents()
        pasteboard.setString(code, forType: .string)

        model.markCopied(account.id)
    }
}
