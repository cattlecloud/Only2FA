// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Foundation
import Observation
import os

public enum AccountStoreError: LocalizedError, Sendable {
    case duplicateAccount
    case secretsUnavailable

    public var errorDescription: String? {
        switch self {
        case .duplicateAccount:
            return "That secret is already in your accounts."
        case .secretsUnavailable:
            return "Only2FA couldn't read its Keychain vault. Restart the app and allow access."
        }
    }
}

/// Owns the in-memory account list, the metadata file, and the Keychain vault.
@MainActor
@Observable
public final class AccountStore {
    /// One store per process: a second instance would mean a second Keychain
    /// read (and a second authorization prompt) at launch.
    public static let shared = AccountStore()

    private static let logger = Logger(subsystem: "net.cattlecloud.only2fa", category: "store")

    public private(set) var accounts: [Account] = []
    public var errorMessage: String?

    private let fileURL: URL
    private var secrets: [UUID: String] = [:]
    private var secretsAvailable = true

    public init(fileURL: URL = AccountStore.defaultFileURL) {
        self.fileURL = fileURL
        Self.logger.notice("store initialized")
        load()
    }

    public func add(_ account: Account) throws {
        guard secretsAvailable else { throw AccountStoreError.secretsUnavailable }
        guard !accounts.contains(where: { $0.secret == account.secret }) else {
            throw AccountStoreError.duplicateAccount
        }

        let previousAccounts = accounts
        let previousSecrets = secrets

        accounts.append(account)
        secrets[account.id] = account.secret

        do {
            try Keychain.saveSecrets(secrets)
        } catch {
            accounts = previousAccounts
            secrets = previousSecrets
            throw error
        }

        do {
            try save()
        } catch {
            accounts = previousAccounts
            secrets = previousSecrets
            try? Keychain.saveSecrets(previousSecrets)
            throw error
        }
    }

    public func delete(_ account: Account) throws {
        guard secretsAvailable else { throw AccountStoreError.secretsUnavailable }

        let previousAccounts = accounts
        let previousSecrets = secrets

        accounts.removeAll { $0.id == account.id }
        secrets.removeValue(forKey: account.id)

        do {
            try save()
            try Keychain.saveSecrets(secrets)
        } catch {
            accounts = previousAccounts
            secrets = previousSecrets
            try? save()
            try? Keychain.saveSecrets(previousSecrets)
            throw error
        }
    }

    // MARK: - Storage

    public nonisolated static var defaultFileURL: URL {
        let support = FileManager.default
            .urls(for: .applicationSupportDirectory, in: .userDomainMask)
            .first ?? URL(fileURLWithPath: NSHomeDirectory()).appendingPathComponent("Library/Application Support")
        return support
            .appending(path: "Only2FA", directoryHint: .isDirectory)
            .appending(path: "accounts.json")
    }

    private func load() {
        guard FileManager.default.fileExists(atPath: fileURL.path) else {
            accounts = []
            secrets = [:]
            return
        }

        do {
            let data = try Data(contentsOf: fileURL)
            let decoder = JSONDecoder()
            decoder.dateDecodingStrategy = .iso8601
            let records = try decoder.decode([Account].self, from: data)

            guard !records.isEmpty else {
                accounts = []
                secrets = [:]
                return
            }

            // One Keychain read for the whole vault.
            let stored = try Keychain.loadSecrets() ?? [:]

            var kept: [Account] = []
            for var record in records {
                guard let secret = stored[record.id] else { continue }
                record.secret = secret
                kept.append(record)
            }

            secrets = stored
            accounts = kept

            let dropped = records.count - kept.count
            if dropped > 0 {
                // Persist the dropped metadata so the notice appears only once.
                try? save()
                errorMessage = dropped == 1
                    ? "1 account could not be opened because secret storage changed. Re-add it with its Base32 secret."
                    : "\(dropped) accounts could not be opened because secret storage changed. Re-add them with their Base32 secrets."
            }

            // Drop vault entries that no longer map to an account. This is
            // memory-only: no Keychain write during launch.
            let liveIDs = Set(kept.map(\.id))
            let pruned = stored.filter { liveIDs.contains($0.key) }
            if pruned.count != stored.count {
                secrets = pruned
                Self.logger.notice("pruned \(stored.count - pruned.count, privacy: .public) stale vault entries (not persisted)")
            }
        } catch {
            accounts = []
            secrets = [:]
            secretsAvailable = false
            errorMessage = "Could not load accounts: \(error.localizedDescription)"
        }
    }

    private func save() throws {
        let directory = fileURL.deletingLastPathComponent()
        try FileManager.default.createDirectory(
            at: directory,
            withIntermediateDirectories: true,
            attributes: [.posixPermissions: 0o700]
        )

        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        encoder.dateEncodingStrategy = .iso8601
        let data = try encoder.encode(accounts)
        try data.write(to: fileURL, options: .atomic)
        try? FileManager.default.setAttributes([.posixPermissions: 0o600], ofItemAtPath: fileURL.path)
    }
}
