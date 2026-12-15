// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Foundation
import Observation
import os

public enum AccountStoreError: LocalizedError, Sendable {
    case duplicateAccount
    case vaultUnavailable
    case accountUnavailable

    public var errorDescription: String? {
        switch self {
        case .duplicateAccount:
            return "That setup key is already in your accounts."
        case .vaultUnavailable:
            return "Only2FA couldn't read its iCloud Keychain vault. Make sure iCloud Keychain is enabled, then try again."
        case .accountUnavailable:
            return "Only2FA couldn't find that account in the iCloud Keychain vault."
        }
    }
}

/// Projects the synchronizable Keychain log into the account list.
///
/// The Keychain holds the only copy of the data. This object keeps only an
/// in-memory snapshot, re-read at launch, after local changes, when the app
/// becomes active, and periodically while it runs.
@MainActor
@Observable
public final class AccountStore {
    public static let shared: AccountStore = {
        #if DEBUG
        return AccountStore(backend: DebugInMemoryVaultBackend())
        #else
        return AccountStore()
        #endif
    }()

    private static let logger = Logger(subsystem: "net.cattlecloud.only2fa", category: "store")
    private static let refreshInterval: Duration = .seconds(15)

    public private(set) var accounts: [Account] = []
    public var errorMessage: String?

    private let backend: any VaultBackend
    private let now: () -> Date
    private var secretIDByAccount: [UUID: UUID] = [:]
    private var hasLoaded = false
    private var refreshTask: Task<Void, Never>?

    public init(
        backend: any VaultBackend = KeychainVaultBackend(),
        now: @escaping () -> Date = Date.init
    ) {
        self.backend = backend
        self.now = now
        Self.logger.notice("store initialized")
        reload(reportErrors: true)
    }

    // MARK: - Changes

    public func add(_ account: Account) throws {
        guard hasLoaded else { throw AccountStoreError.vaultUnavailable }
        guard !accounts.contains(where: { $0.secret == account.secret }) else {
            throw AccountStoreError.duplicateAccount
        }

        let secretID = UUID()
        let record = VaultRecord.create(account: account, secretID: secretID)
        let secret = VaultSecret(secret: account.secret)

        do {
            let recordItem = try RawVaultItem(
                key: VaultItemKey(kind: .record, id: record.id),
                data: VaultCoding.encode(record)
            )
            let secretItem = try RawVaultItem(
                key: VaultItemKey(kind: .secret, id: secretID),
                data: VaultCoding.encode(secret)
            )

            // The create record is written first. If the secret write then
            // fails, a tombstone suppresses the incomplete account so its
            // create record cannot linger as an unexplained entry.
            try backend.addItem(recordItem)
            do {
                try backend.addItem(secretItem)
            } catch {
                let tombstone = VaultRecord.tombstone(
                    account: account,
                    secretID: secretID,
                    at: now()
                )
                if let item = try? RawVaultItem(
                    key: VaultItemKey(kind: .record, id: tombstone.id),
                    data: VaultCoding.encode(tombstone)
                ) {
                    try? backend.addItem(item)
                }
                _ = reload(reportErrors: false)
                throw error
            }
        } catch {
            throw error
        }

        if !reload(reportErrors: false) {
            // Both Keychain writes succeeded even if the follow-up read did
            // not. Keep the UI consistent until the next refresh.
            if !accounts.contains(where: { $0.id == account.id }) {
                accounts.append(account)
                accounts.sort(by: Self.accountOrder)
                secretIDByAccount[account.id] = secretID
            }
        }
    }

    public func delete(_ account: Account) throws {
        guard hasLoaded else { throw AccountStoreError.vaultUnavailable }
        guard let secretID = secretIDByAccount[account.id] else {
            throw AccountStoreError.accountUnavailable
        }

        let tombstone = VaultRecord.tombstone(
            account: account,
            secretID: secretID,
            at: now()
        )

        // The tombstone is the deletion. It must be durable before the secret
        // is touched, so a failed write leaves the account fully intact.
        do {
            let item = try RawVaultItem(
                key: VaultItemKey(kind: .record, id: tombstone.id),
                data: VaultCoding.encode(tombstone)
            )
            try backend.addItem(item)
        } catch {
            throw error
        }

        if !reload(reportErrors: false) {
            accounts.removeAll { $0.id == account.id }
            secretIDByAccount.removeValue(forKey: account.id)
        }

        // Cleanup is best-effort and idempotent. If it fails, the tombstone
        // keeps the account hidden and a later refresh retries the delete.
        do {
            try backend.deleteItem(VaultItemKey(kind: .secret, id: secretID))
        } catch {
            Self.logger.error("secret cleanup failed; will retry")
        }
    }

    // MARK: - Syncing

    /// Re-reads iCloud Keychain. Automatic refreshes log failures instead of
    /// showing an alert every interval; the existing list remains usable.
    public func refresh() {
        _ = reload(reportErrors: false)
    }

    /// Periodic reads stand in for a Keychain change notification, which
    /// Apple does not provide for synchronizable items.
    public func startRefreshing() {
        guard refreshTask == nil else { return }
        refreshTask = Task { [weak self] in
            while !Task.isCancelled {
                try? await Task.sleep(for: Self.refreshInterval)
                guard let self, !Task.isCancelled else { return }
                self.refresh()
            }
        }
    }

    // MARK: - Projection and maintenance

    @discardableResult
    private func reload(reportErrors: Bool) -> Bool {
        do {
            let items = try backend.listItems()
            let vault = DecodedVault(items: items)
            let projection = VaultProjection(vault, now: now())

            performMaintenance(items: items, vault: vault, projection: projection)
            apply(projection)
            hasLoaded = true
            if errorMessage != nil {
                errorMessage = nil
            }
            return true
        } catch {
            Self.logger.error("vault reload failed: \(String(describing: error), privacy: .public)")
            if reportErrors {
                errorMessage = error.localizedDescription
            }
            return false
        }
    }

    private func apply(_ projection: VaultProjection) {
        accounts = projection.accounts
        secretIDByAccount = projection.secretIDByAccount
    }

    /// Retires account histories whose tombstones are more than 30 days old.
    /// Order matters: create records and secret items go first, and the
    /// tombstones are removed only after those deletions succeed. If anything
    /// fails, the tombstone stays and the whole operation is retried later.
    private func performMaintenance(
        items: [RawVaultItem],
        vault: DecodedVault,
        projection: VaultProjection
    ) {
        let present = Set(items.map(\.key))
        let expiredSecretIDs = Set(projection.expiredAccounts.flatMap(\.secretIDs))

        for history in projection.expiredAccounts {
            var readyForTombstones = true

            for recordID in history.createRecordIDs {
                readyForTombstones = deleteIfPresent(
                    VaultItemKey(kind: .record, id: recordID),
                    present: present
                ) && readyForTombstones
            }
            guard readyForTombstones else { continue }

            for secretID in history.secretIDs {
                readyForTombstones = deleteIfPresent(
                    VaultItemKey(kind: .secret, id: secretID),
                    present: present
                ) && readyForTombstones
            }
            guard readyForTombstones else { continue }

            for recordID in history.tombstoneRecordIDs {
                _ = deleteIfPresent(
                    VaultItemKey(kind: .record, id: recordID),
                    present: present
                )
            }
        }

        // Secrets of more recently deleted accounts are removed immediately;
        // only their create records and tombstones remain until they expire.
        for secretID in projection.secretsToClean.subtracting(expiredSecretIDs) {
            _ = deleteIfPresent(
                VaultItemKey(kind: .secret, id: secretID),
                present: present
            )
        }
    }

    private func deleteIfPresent(_ key: VaultItemKey, present: Set<VaultItemKey>) -> Bool {
        guard present.contains(key) else { return true }
        do {
            try backend.deleteItem(key)
            return true
        } catch {
            Self.logger.error("vault cleanup failed; tombstone retained")
            return false
        }
    }

    private static func accountOrder(_ lhs: Account, _ rhs: Account) -> Bool {
        if lhs.createdAt != rhs.createdAt { return lhs.createdAt < rhs.createdAt }
        return lhs.id.uuidString < rhs.id.uuidString
    }
}
