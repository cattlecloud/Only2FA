// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Only2FACore
import SwiftUI

struct ContentView: View {
    let store: AccountStore
    let model: AppModel

    var body: some View {
        let showAddAccount = model.showAddAccount
        let errorMessage = store.errorMessage
        let pendingDeletion = model.pendingDeletion

        return ZStack {
            Color.clear.ignoresSafeArea()

            VStack(spacing: 0) {
                header
                rule
                if store.accounts.isEmpty {
                    emptyState
                } else {
                    accountList
                }
                rule
                footer
            }
        }
        .frame(minWidth: 420, minHeight: 360)
        .sheet(isPresented: Binding(
            get: { showAddAccount },
            set: { model.showAddAccount = $0 }
        )) {
            AddAccountView(store: store, form: model.addForm)
        }
        .alert("Only2FA", isPresented: Binding(
            get: { errorMessage != nil },
            set: { if !$0 { store.errorMessage = nil } }
        )) {
            Button("OK", role: .cancel) {}
        } message: {
            Text(errorMessage ?? "")
        }
        .confirmationDialog(
            Text(pendingDeletion.map { "Delete \($0.title)?" } ?? "Delete account?"),
            isPresented: Binding(
                get: { pendingDeletion != nil },
                set: { if !$0 { model.pendingDeletion = nil } }
            ),
            titleVisibility: .visible,
            presenting: pendingDeletion
        ) { account in
            Button("Delete", role: .destructive) {
                delete(account)
                model.pendingDeletion = nil
            }
            Button("Cancel", role: .cancel) {}
        } message: { account in
            Text("This removes \(account.title) from every Mac signed in to this iCloud Keychain. It can't be undone.")
        }
    }

    private var header: some View {
        HStack(spacing: 8) {
            Text("Accounts")
                .font(.system(size: 13, weight: .semibold))
                .foregroundStyle(Theme.text)

            Text("\(store.accounts.count)")
                .font(.system(size: 10, weight: .medium, design: .monospaced))
                .foregroundStyle(Theme.textMuted)
                .padding(.horizontal, 6)
                .padding(.vertical, 1)
                .background(Theme.surfaceRaised, in: Capsule())

            Spacer()

            addButton
        }
        .padding(.horizontal, 16)
        .frame(height: 48)
        .glassChrome()
    }

    @ViewBuilder
    private var addButton: some View {
        let button = Button {
            model.beginAdd()
        } label: {
            Image(systemName: "plus")
                .font(.system(size: 12, weight: .bold))
                .foregroundStyle(Theme.primaryInk)
                .frame(width: 28, height: 28)
        }
        .buttonStyle(.plain)
        .help("Add Account (⌘N)")

        if #available(macOS 26.0, *) {
            button.glassEffect(
                .regular.tint(Theme.primary.opacity(0.9)).interactive(),
                in: Circle()
            )
        } else {
            button
                .background {
                    Circle().fill(Theme.brassGradient)
                }
                .overlay {
                    Circle().strokeBorder(Color.white.opacity(0.28), lineWidth: 1)
                }
                .shadow(color: Theme.primary.opacity(0.25), radius: 6, y: 2)
        }
    }

    private var rule: some View {
        Rectangle()
            .fill(Theme.hairline)
            .frame(height: 1)
    }

    private var accountList: some View {
        ScrollView {
            LazyVStack(spacing: 8) {
                ForEach(store.accounts) { account in
                    AccountRow(account: account, model: model) {
                        model.pendingDeletion = account
                    }
                }
            }
            .padding(.horizontal, 12)
            .padding(.vertical, 12)
        }
    }

    private var footer: some View {
        HStack(spacing: 6) {
            Image(systemName: "lock.fill")
                .font(.system(size: 10, weight: .semibold))
                .foregroundStyle(Theme.textMuted)

            Link(destination: URL(string: "https://onlylogins.net")!) {
                Text("onlylogins.net")
                    .font(.system(size: 11, weight: .semibold))
                    .foregroundStyle(Theme.primary)
            }
            .buttonStyle(.plain)
            .help("Open onlylogins.net")

            Spacer()
        }
        .padding(.horizontal, 16)
        .frame(height: 34)
        .glassChrome()
    }

    private var emptyState: some View {
        VStack(spacing: 10) {
            Image(systemName: "key.fill")
                .font(.system(size: 26))
                .foregroundStyle(Theme.brandAccent)
                .frame(width: 56, height: 56)
                .background {
                    Circle().fill(.ultraThinMaterial)
                }
                .overlay {
                    Circle().strokeBorder(Theme.cardStroke, lineWidth: 1)
                }
                .shadow(color: Theme.shadow, radius: 10, y: 4)
                .padding(.bottom, 4)

            Text("No accounts yet")
                .font(.system(size: 15, weight: .semibold))
                .foregroundStyle(Theme.text)

            Text("Press ⌘N, then paste the account's Base32 secret.")
                .font(.system(size: 12))
                .foregroundStyle(Theme.textMuted)
                .multilineTextAlignment(.center)
                .fixedSize(horizontal: false, vertical: true)

            Text("Accounts sync between your Macs through iCloud Keychain.")
                .font(.system(size: 11))
                .foregroundStyle(Theme.textMuted)
                .multilineTextAlignment(.center)
                .fixedSize(horizontal: false, vertical: true)

            Button("Add Account") { model.beginAdd() }
                .buttonStyle(BrassButtonStyle())
                .padding(.top, 8)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .padding(24)
    }

    private func delete(_ account: Account) {
        do {
            try store.delete(account)
        } catch {
            store.errorMessage = error.localizedDescription
        }
    }
}
