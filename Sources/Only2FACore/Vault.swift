// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Foundation
import os

public enum VaultItemKind: String, Sendable {
    case record
    case secret
}

public struct VaultItemKey: Hashable, Sendable {
    public let kind: VaultItemKind
    public let id: UUID

    public init(kind: VaultItemKind, id: UUID) {
        self.kind = kind
        self.id = id
    }
}

/// One synchronizable Keychain item, before its payload is interpreted.
public struct RawVaultItem: Equatable, Sendable {
    public let key: VaultItemKey
    public let data: Data

    public init(key: VaultItemKey, data: Data) {
        self.key = key
        self.data = data
    }
}

/// The synchronizable Keychain is the source of truth. Nothing here updates a
/// record in place: account records are only added, and the only deletions are
/// maintenance of secrets and of histories whose tombstone has expired.
public protocol VaultBackend {
    func listItems() throws -> [RawVaultItem]
    func addItem(_ item: RawVaultItem) throws
    func deleteItem(_ key: VaultItemKey) throws
}

#if DEBUG
/// Debug builds run without the restricted Keychain entitlement used by the
/// App Store build, so `just run` uses an in-memory vault. Release builds
/// always use `KeychainVaultBackend`; this type does not exist there.
public final class DebugInMemoryVaultBackend: VaultBackend {
    private var items: [VaultItemKey: Data] = [:]

    public init() {}

    public func listItems() throws -> [RawVaultItem] {
        items.keys
            .sorted { lhs, rhs in
                if lhs.kind != rhs.kind { return lhs.kind.rawValue < rhs.kind.rawValue }
                return lhs.id.uuidString < rhs.id.uuidString
            }
            .map { RawVaultItem(key: $0, data: items[$0]!) }
    }

    public func addItem(_ item: RawVaultItem) throws {
        items[item.key] = item.data
    }

    public func deleteItem(_ key: VaultItemKey) throws {
        items.removeValue(forKey: key)
    }
}
#endif

// MARK: - Records

/// The non-secret account details written once when an account is created.
public struct AccountDetails: Codable, Hashable, Sendable {
    public var issuer: String
    public var name: String
    public var algorithm: Account.Algorithm
    public var digits: Int
    public var period: Int

    public init(
        issuer: String,
        name: String,
        algorithm: Account.Algorithm,
        digits: Int,
        period: Int
    ) {
        self.issuer = issuer
        self.name = name
        self.algorithm = algorithm
        self.digits = digits
        self.period = period
    }

    init(account: Account) {
        self.init(
            issuer: account.issuer,
            name: account.name,
            algorithm: account.algorithm,
            digits: account.digits,
            period: account.period
        )
    }
}

/// An immutable fact in the account log: either an account was created or it
/// was deleted. Secrets are never stored in this record.
public struct VaultRecord: Codable, Hashable, Sendable {
    public enum Kind: String, Codable, Sendable {
        case create
        case delete
    }

    public static let currentSchemaVersion = 1

    public var schemaVersion: Int
    public var id: UUID
    public var accountID: UUID
    public var secretID: UUID
    public var kind: Kind
    public var recordedAt: Date
    public var account: AccountDetails?

    public init(
        id: UUID = UUID(),
        accountID: UUID,
        secretID: UUID,
        kind: Kind,
        recordedAt: Date,
        account: AccountDetails? = nil
    ) {
        self.schemaVersion = Self.currentSchemaVersion
        self.id = id
        self.accountID = accountID
        self.secretID = secretID
        self.kind = kind
        self.recordedAt = recordedAt
        self.account = account
    }

    public static func create(
        recordID: UUID = UUID(),
        account: Account,
        secretID: UUID
    ) -> VaultRecord {
        VaultRecord(
            id: recordID,
            accountID: account.id,
            secretID: secretID,
            kind: .create,
            recordedAt: account.createdAt,
            account: AccountDetails(account: account)
        )
    }

    public static func tombstone(
        recordID: UUID = UUID(),
        account: Account,
        secretID: UUID,
        at date: Date
    ) -> VaultRecord {
        VaultRecord(
            id: recordID,
            accountID: account.id,
            secretID: secretID,
            kind: .delete,
            recordedAt: date
        )
    }
}

/// The encrypted value of a secret item.
public struct VaultSecret: Codable, Equatable, Sendable {
    public static let currentSchemaVersion = 1

    public var schemaVersion: Int
    public var secret: String

    public init(secret: String) {
        self.schemaVersion = Self.currentSchemaVersion
        self.secret = secret
    }
}

enum VaultCoding {
    static func encode<T: Encodable>(_ value: T) throws -> Data {
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.sortedKeys]
        encoder.dateEncodingStrategy = .iso8601
        return try encoder.encode(value)
    }

    static func decode<T: Decodable>(_ type: T.Type, from data: Data) throws -> T {
        let decoder = JSONDecoder()
        decoder.dateDecodingStrategy = .iso8601
        return try decoder.decode(type, from: data)
    }
}

// MARK: - Projection

/// The valid, understood portion of a Keychain snapshot. Unreadable records
/// and records from a newer schema are omitted but never treated as deletions.
struct DecodedVault {
    private static let logger = Logger(subsystem: "net.cattlecloud.only2fa", category: "vault")

    var records: [VaultRecord] = []
    var secrets: [UUID: VaultSecret] = [:]
    var ignoredItems = 0

    init(items: [RawVaultItem]) {
        for item in items {
            do {
                switch item.key.kind {
                case .record:
                    let record = try VaultCoding.decode(VaultRecord.self, from: item.data)
                    guard record.schemaVersion == VaultRecord.currentSchemaVersion else {
                        ignoredItems += 1
                        continue
                    }
                    if record.kind == .create && record.account == nil {
                        ignoredItems += 1
                        continue
                    }
                    records.append(record)
                case .secret:
                    let secret = try VaultCoding.decode(VaultSecret.self, from: item.data)
                    guard secret.schemaVersion == VaultSecret.currentSchemaVersion,
                          !secret.secret.isEmpty else {
                        ignoredItems += 1
                        continue
                    }
                    secrets[item.key.id] = secret
                }
            } catch {
                ignoredItems += 1
            }
        }

        if ignoredItems > 0 {
            let count = ignoredItems
            Self.logger.notice("ignored \(count, privacy: .public) unreadable or newer vault items")
        }
    }
}

/// An account whose tombstone is old enough to retire, along with the records
/// and secret that must be removed before its tombstones can be removed.
struct ExpiredAccountHistory: Equatable {
    var accountID: UUID
    var createRecordIDs: [UUID]
    var tombstoneRecordIDs: [UUID]
    var secretIDs: Set<UUID>
}

struct VaultProjection {
    static let tombstoneLifetime: TimeInterval = 30 * 24 * 60 * 60

    var accounts: [Account]
    var secretIDByAccount: [UUID: UUID]
    /// Secrets belonging to deleted accounts that should be removed now.
    var secretsToClean: Set<UUID>
    /// Deleted accounts whose history can be retired after the safety window.
    var expiredAccounts: [ExpiredAccountHistory]

    init(_ vault: DecodedVault, now: Date) {
        let creates = vault.records.filter { $0.kind == .create && $0.account != nil }
        let deletes = vault.records.filter { $0.kind == .delete }

        let createsByAccount = Dictionary(grouping: creates, by: \.accountID)
        let deletesByAccount = Dictionary(grouping: deletes, by: \.accountID)

        var visibleAccounts: [Account] = []
        var visibleSecretIDs: [UUID: UUID] = [:]
        var liveSecretIDs = Set<UUID>()

        for (accountID, accountCreates) in createsByAccount {
            guard deletesByAccount[accountID] == nil else { continue }

            // There is one create record per account in normal operation.
            // Sorting makes even a corrupt duplicate deterministic.
            let ordered = accountCreates.sorted {
                if $0.recordedAt != $1.recordedAt { return $0.recordedAt < $1.recordedAt }
                return $0.id.uuidString < $1.id.uuidString
            }
            guard let record = ordered.first, let details = record.account else { continue }
            liveSecretIDs.insert(record.secretID)
            guard let secret = vault.secrets[record.secretID] else { continue }

            visibleAccounts.append(Account(
                id: accountID,
                issuer: details.issuer,
                name: details.name,
                secret: secret.secret,
                algorithm: details.algorithm,
                digits: details.digits,
                period: details.period,
                createdAt: record.recordedAt
            ))
            visibleSecretIDs[accountID] = record.secretID
        }

        visibleAccounts.sort {
            if $0.createdAt != $1.createdAt { return $0.createdAt < $1.createdAt }
            return $0.id.uuidString < $1.id.uuidString
        }

        var clean = Set<UUID>()
        for tombstone in deletes {
            clean.insert(tombstone.secretID)
        }
        for (accountID, accountCreates) in createsByAccount where deletesByAccount[accountID] != nil {
            for record in accountCreates {
                clean.insert(record.secretID)
            }
        }
        clean.subtract(liveSecretIDs)

        let cutoff = now.addingTimeInterval(-Self.tombstoneLifetime)
        var expired: [ExpiredAccountHistory] = []
        for (accountID, tombstones) in deletesByAccount {
            guard tombstones.contains(where: { $0.recordedAt < cutoff }) else { continue }

            let accountRecords = vault.records.filter { $0.accountID == accountID }
            var secretIDs = Set(accountRecords.map(\.secretID))
            secretIDs.formUnion(tombstones.map(\.secretID))

            expired.append(ExpiredAccountHistory(
                accountID: accountID,
                createRecordIDs: accountRecords.filter { $0.kind == .create }.map(\.id),
                tombstoneRecordIDs: accountRecords.filter { $0.kind == .delete }.map(\.id),
                secretIDs: secretIDs
            ))
        }
        expired.sort { $0.accountID.uuidString < $1.accountID.uuidString }

        self.accounts = visibleAccounts
        self.secretIDByAccount = visibleSecretIDs
        self.secretsToClean = clean
        self.expiredAccounts = expired
    }
}
