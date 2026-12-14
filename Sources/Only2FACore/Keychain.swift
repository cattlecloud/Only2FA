// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Foundation
import Security
import os

public enum KeychainError: LocalizedError, Sendable {
    case failure(OSStatus)

    public var errorDescription: String? {
        switch self {
        case .failure(let status):
            let message = SecCopyErrorMessageString(status, nil) as String? ?? "OSStatus \(status)"
            return "Keychain error: \(message)"
        }
    }
}

/// A single generic-password item holds every account secret as a JSON
/// dictionary keyed by account UUID. One item means one ACL check per launch
/// instead of one per account (plus the old orphan scan).
public enum Keychain {
    public static let service = "net.cattlecloud.only2fa"
    private static let vaultAccount = "vault"
    private static let logger = Logger(subsystem: "net.cattlecloud.only2fa", category: "keychain")

    public static func loadSecrets() throws -> [UUID: String]? {
        var query = vaultQuery
        query[kSecReturnData as String] = true
        query[kSecMatchLimit as String] = kSecMatchLimitOne

        var item: CFTypeRef?
        let status = SecItemCopyMatching(query as CFDictionary, &item)

        switch status {
        case errSecSuccess:
            guard let data = item as? Data else { throw KeychainError.failure(status) }
            let decoded = try JSONDecoder().decode([String: String].self, from: data)
            var secrets: [UUID: String] = [:]
            for (key, value) in decoded {
                guard let id = UUID(uuidString: key) else { continue }
                secrets[id] = value
            }
            logger.notice("vault read: \(secrets.count, privacy: .public) secrets")
            return secrets
        case errSecItemNotFound:
            logger.notice("vault read: none")
            return nil
        default:
            logger.error("vault read failed: \(status, privacy: .public)")
            throw KeychainError.failure(status)
        }
    }

    public static func saveSecrets(_ secrets: [UUID: String]) throws {
        guard !secrets.isEmpty else {
            try deleteSecrets()
            return
        }

        var encoded: [String: String] = [:]
        for (id, secret) in secrets {
            encoded[id.uuidString] = secret
        }
        let data = try JSONEncoder().encode(encoded)

        let updateStatus = SecItemUpdate(
            vaultQuery as CFDictionary,
            [kSecValueData as String: data] as CFDictionary
        )
        if updateStatus == errSecSuccess {
            logger.notice("vault write (update): \(secrets.count, privacy: .public) secrets")
            return
        }
        guard updateStatus == errSecItemNotFound else {
            logger.error("vault update failed: \(updateStatus, privacy: .public)")
            throw KeychainError.failure(updateStatus)
        }

        var item = vaultQuery
        item[kSecValueData as String] = data
        item[kSecAttrLabel as String] = "Only2FA"

        let addStatus = SecItemAdd(item as CFDictionary, nil)
        guard addStatus == errSecSuccess else {
            logger.error("vault add failed: \(addStatus, privacy: .public)")
            throw KeychainError.failure(addStatus)
        }
        logger.notice("vault write (add): \(secrets.count, privacy: .public) secrets")
    }

    public static func deleteSecrets() throws {
        let status = SecItemDelete(vaultQuery as CFDictionary)
        guard status == errSecSuccess || status == errSecItemNotFound else {
            logger.error("vault delete failed: \(status, privacy: .public)")
            throw KeychainError.failure(status)
        }
        logger.notice("vault delete")
    }

    private static var vaultQuery: [String: Any] {
        [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: service,
            kSecAttrAccount as String: vaultAccount,
        ]
    }
}
