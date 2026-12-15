// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Foundation
import Security
import os

public enum KeychainError: LocalizedError, Sendable {
    case failure(OSStatus)
    case invalidItem

    public var errorDescription: String? {
        switch self {
        case .failure(let status):
            let message = SecCopyErrorMessageString(status, nil) as String? ?? "OSStatus \(status)"
            return "Keychain error: \(message)"
        case .invalidItem:
            return "Keychain returned an item Only2FA could not understand."
        }
    }
}

/// Stores every account record and secret as its own synchronizable generic
/// password in Apple's data-protection Keychain. The Keychain and iCloud
/// Keychain are the only storage and transport; the app has no local vault.
public final class KeychainVaultBackend: VaultBackend, Sendable {
    public static let service = "net.cattlecloud.only2fa"
    public static let accessGroup = "net.cattlecloud.only2fa"

    private static let logger = Logger(subsystem: "net.cattlecloud.only2fa", category: "keychain")
    private static let recordPrefix = "record."
    private static let secretPrefix = "secret."

    public init() {}

    public func listItems() throws -> [RawVaultItem] {
        let query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: Self.service,
            kSecAttrSynchronizable as String: kSecAttrSynchronizableAny,
            kSecUseDataProtectionKeychain as String: true,
            kSecReturnAttributes as String: true,
            kSecReturnData as String: true,
            kSecMatchLimit as String: kSecMatchLimitAll,
        ]

        var result: CFTypeRef?
        let status = SecItemCopyMatching(query as CFDictionary, &result)

        if status == errSecItemNotFound {
            Self.logger.notice("vault read: none")
            return []
        }
        guard status == errSecSuccess else {
            Self.logger.error("vault read failed: \(status, privacy: .public)")
            throw KeychainError.failure(status)
        }
        guard let entries = result as? [[String: Any]] else {
            throw KeychainError.invalidItem
        }

        var items: [RawVaultItem] = []
        items.reserveCapacity(entries.count)
        for entry in entries {
            guard let account = entry[kSecAttrAccount as String] as? String,
                  let data = entry[kSecValueData as String] as? Data,
                  let key = Self.key(from: account) else {
                // Unknown names stay untouched so another version's data is
                // never mistaken for something this version can delete.
                continue
            }
            items.append(RawVaultItem(key: key, data: data))
        }

        Self.logger.notice("vault read: \(items.count, privacy: .public) items")
        return items
    }

    public func addItem(_ item: RawVaultItem) throws {
        let query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: Self.service,
            kSecAttrAccount as String: Self.account(for: item.key),
            kSecAttrSynchronizable as String: true,
            kSecAttrAccessible as String: kSecAttrAccessibleWhenUnlocked,
            kSecUseDataProtectionKeychain as String: true,
            kSecAttrLabel as String: "Only2FA",
            kSecValueData as String: item.data,
        ]

        let status = SecItemAdd(query as CFDictionary, nil)
        if status == errSecSuccess {
            Self.logger.notice("vault add: \(item.key.kind.rawValue, privacy: .public)")
            return
        }
        if status == errSecDuplicateItem {
            // Retrying the same immutable write is harmless.
            Self.logger.notice("vault add: item already exists")
            return
        }
        Self.logger.error("vault add failed: \(status, privacy: .public)")
        throw KeychainError.failure(status)
    }

    public func deleteItem(_ key: VaultItemKey) throws {
        let query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: Self.service,
            kSecAttrAccount as String: Self.account(for: key),
            kSecAttrSynchronizable as String: kSecAttrSynchronizableAny,
            kSecUseDataProtectionKeychain as String: true,
        ]

        let status = SecItemDelete(query as CFDictionary)
        if status == errSecSuccess || status == errSecItemNotFound {
            Self.logger.notice("vault delete: \(key.kind.rawValue, privacy: .public)")
            return
        }
        Self.logger.error("vault delete failed: \(status, privacy: .public)")
        throw KeychainError.failure(status)
    }

    private static func account(for key: VaultItemKey) -> String {
        switch key.kind {
        case .record:
            return recordPrefix + key.id.uuidString
        case .secret:
            return secretPrefix + key.id.uuidString
        }
    }

    private static func key(from account: String) -> VaultItemKey? {
        if account.hasPrefix(recordPrefix) {
            guard let id = UUID(uuidString: String(account.dropFirst(recordPrefix.count))) else { return nil }
            return VaultItemKey(kind: .record, id: id)
        }
        if account.hasPrefix(secretPrefix) {
            guard let id = UUID(uuidString: String(account.dropFirst(secretPrefix.count))) else { return nil }
            return VaultItemKey(kind: .secret, id: id)
        }
        return nil
    }
}
