// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import AppKit
import Only2FACore
import SwiftUI

struct AddAccountView: View {
    let store: AccountStore
    @ObservedObject var form: AddAccountModel

    @Environment(\.dismiss) private var dismiss
    @FocusState private var inputFocused: Bool

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            VStack(alignment: .leading, spacing: 4) {
                Text("Add Account")
                    .font(.system(size: 17, weight: .bold))
                    .foregroundStyle(Theme.text)

                Text("Paste a Base32 secret (or otpauth://). It will sync through iCloud Keychain.")
                    .font(.system(size: 12))
                    .foregroundStyle(Theme.textMuted)
            }

            inputField

            HStack(alignment: .top, spacing: 12) {
                LabeledField(label: "Issuer", prompt: "Gmail", text: textBinding(\.issuer))
                LabeledField(label: "Account", prompt: "you@example.com", text: textBinding(\.name))
            }

            if let errorMessage = form.errorMessage {
                Text(errorMessage)
                    .font(.system(size: 11))
                    .foregroundStyle(Theme.danger)
                    .fixedSize(horizontal: false, vertical: true)
            } else if let parsed = form.parsed {
                Text("\(parsed.algorithm.label) · \(parsed.digits) digits · \(parsed.period)s")
                    .font(.system(size: 11))
                    .foregroundStyle(Theme.textMuted)
            }

            HStack(spacing: 10) {
                Spacer()

                Button("Cancel") { dismiss() }
                    .buttonStyle(QuietButtonStyle())
                    .keyboardShortcut(.cancelAction)

                Button("Add") { add() }
                    .buttonStyle(BrassButtonStyle())
                    .disabled(!form.canAdd)
                    .opacity(form.canAdd ? 1 : 0.45)
                    .keyboardShortcut(.defaultAction)
            }
            .padding(.top, 4)
        }
        .padding(20)
        .frame(width: 460)
        .presentationBackground(.ultraThinMaterial)
        .onAppear {
            form.prefillFromClipboard()
            // The sheet needs a beat to become the key window before focus
            // is accepted, particularly in an unbundled executable.
            Task {
                try? await Task.sleep(for: .milliseconds(100))
                inputFocused = true
            }
        }
    }

    private var inputField: some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack {
                Text("BASE32 SECRET")
                    .font(.system(size: 10, weight: .semibold))
                    .tracking(0.6)
                    .foregroundStyle(Theme.textMuted)

                Spacer()

                Button("Paste") { form.pasteClipboard() }
                    .buttonStyle(.plain)
                    .font(.system(size: 11, weight: .semibold))
                    .foregroundStyle(Theme.primary)
            }

            TextField(
                "JBSWY3DPEHPK3PXP",
                text: Binding(get: { form.input }, set: { form.update($0) }),
                axis: .vertical
            )
            .textFieldStyle(.plain)
            .font(.system(size: 12, design: .monospaced))
            .foregroundStyle(Theme.text)
            .lineLimit(1...3)
            .padding(10)
            .background(Theme.input, in: RoundedRectangle(cornerRadius: 7, style: .continuous))
            .overlay {
                RoundedRectangle(cornerRadius: 7, style: .continuous)
                    .strokeBorder(
                        inputFocused ? Theme.primary : Theme.border,
                        lineWidth: inputFocused ? 1.5 : 1
                    )
                    .shadow(
                        color: inputFocused ? Theme.primary.opacity(0.25) : .clear,
                        radius: 6
                    )
                    .allowsHitTesting(false)
            }
            .focused($inputFocused)
        }
    }

    private func textBinding(_ keyPath: ReferenceWritableKeyPath<AddAccountModel, String>) -> Binding<String> {
        Binding(
            get: { form[keyPath: keyPath] },
            set: { form[keyPath: keyPath] = $0 }
        )
    }

    private func add() {
        guard let parsed = form.parsed else { return }

        let account = Account(
            issuer: form.trimmedIssuer,
            name: form.trimmedName,
            secret: parsed.secret,
            algorithm: parsed.algorithm,
            digits: parsed.digits,
            period: parsed.period
        )

        do {
            try store.add(account)
            dismiss()
        } catch {
            form.errorMessage = error.localizedDescription
        }
    }
}

private struct LabeledField: View {
    let label: String
    let prompt: String
    @Binding var text: String

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(label.uppercased())
                .font(.system(size: 10, weight: .semibold))
                .tracking(0.6)
                .foregroundStyle(Theme.textMuted)

            TextField(prompt, text: $text)
                .textFieldStyle(.plain)
                .font(.system(size: 13))
                .foregroundStyle(Theme.text)
                .padding(.horizontal, 10)
                .frame(height: 30)
                .background(Theme.input, in: RoundedRectangle(cornerRadius: 7, style: .continuous))
                .overlay {
                    RoundedRectangle(cornerRadius: 7, style: .continuous)
                        .strokeBorder(Theme.border, lineWidth: 1)
                        .allowsHitTesting(false)
                }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}
