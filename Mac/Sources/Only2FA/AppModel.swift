// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import AppKit
import Combine
import Only2FACore
import Observation

/// Window-level UI state. Held by the `App` so it survives view updates
/// without needing `@State` (whose macro plugin ships only with Xcode).
@Observable
final class AppModel {
    var showAddAccount = false
    var hoveredAccountID: UUID?
    var copiedAccountID: UUID?
    var pendingDeletion: Account?

    let addForm = AddAccountModel()

    private var copyGeneration = 0

    func beginAdd() {
        addForm.reset()
        showAddAccount = true
        // Re-activate: launching from a shell does not reliably make this
        // process the frontmost app, and a sheet that is not key will not
        // accept keyboard input.
        NSApp.activate()
    }

    func markCopied(_ id: UUID) {
        copiedAccountID = id
        copyGeneration += 1
        let generation = copyGeneration

        Task {
            try? await Task.sleep(for: .seconds(1.2))
            if copyGeneration == generation { copiedAccountID = nil }
        }
    }
}

/// Field state for the add sheet. Owned by `AppModel` for the same reason.
/// Uses `ObservableObject`/`@Published` so the text fields and the preview
/// line refresh through property-wrapper invalidation rather than through
/// Observation reads (which only track what `body` touches directly).
final class AddAccountModel: ObservableObject {
    @Published var input = ""
    @Published var issuer = ""
    @Published var name = ""
    @Published var parsed: OTPAuthURL?
    @Published var errorMessage: String?

    var trimmedIssuer: String {
        issuer.trimmingCharacters(in: .whitespacesAndNewlines)
    }

    var trimmedName: String {
        name.trimmingCharacters(in: .whitespacesAndNewlines)
    }

    var canAdd: Bool {
        parsed != nil && !trimmedIssuer.isEmpty
    }

    func reset() {
        input = ""
        issuer = ""
        name = ""
        parsed = nil
        errorMessage = nil
    }

    func update(_ raw: String) {
        input = raw

        let trimmed = raw.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !trimmed.isEmpty else {
            parsed = nil
            errorMessage = nil
            return
        }

        do {
            let value = try OTPAuthURL.parse(trimmed)
            parsed = value
            errorMessage = nil

            if value.issuer.isEmpty {
                issuer = value.name
                name = ""
            } else {
                issuer = value.issuer
                name = value.name
            }
        } catch {
            parsed = nil
            errorMessage = error.localizedDescription
        }
    }

    func prefillFromClipboard() {
        guard input.isEmpty,
              let clipboard = NSPasteboard.general.string(forType: .string) else { return }

        let candidate = clipboard.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !candidate.isEmpty, (try? OTPAuthURL.parse(candidate)) != nil else { return }
        update(candidate)
    }

    func pasteClipboard() {
        guard let clipboard = NSPasteboard.general.string(forType: .string) else { return }
        update(clipboard.trimmingCharacters(in: .whitespacesAndNewlines))
    }
}
