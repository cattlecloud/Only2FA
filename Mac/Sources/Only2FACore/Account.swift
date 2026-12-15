// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Foundation

/// A single TOTP account as shown in the UI.
///
/// This value is never persisted. The synced Keychain stores its non-secret
/// details in a `VaultRecord` and its secret in a separate secret item. The
/// secret is still deliberately omitted from `CodingKeys` as a safeguard
/// against accidentally serializing a complete account.
public struct Account: Identifiable, Codable, Hashable, Sendable {
    public enum Algorithm: String, Codable, Hashable, Sendable, CaseIterable {
        case sha1 = "SHA1"
        case sha256 = "SHA256"
        case sha512 = "SHA512"

        public var label: String {
            switch self {
            case .sha1: return "SHA-1"
            case .sha256: return "SHA-256"
            case .sha512: return "SHA-512"
            }
        }
    }

    public var id: UUID
    public var issuer: String
    public var name: String
    /// Normalized Base32 secret. Never serialized.
    public var secret: String = ""
    public var algorithm: Algorithm
    public var digits: Int
    public var period: Int
    public var createdAt: Date

    public init(
        id: UUID = UUID(),
        issuer: String,
        name: String,
        secret: String,
        algorithm: Algorithm = .sha1,
        digits: Int = 6,
        period: Int = 30,
        createdAt: Date = .now
    ) {
        self.id = id
        self.issuer = issuer
        self.name = name
        self.secret = secret
        self.algorithm = algorithm
        self.digits = digits
        self.period = period
        self.createdAt = createdAt
    }

    public var title: String {
        issuer.isEmpty ? name : issuer
    }

    public var subtitle: String {
        issuer.isEmpty ? "" : name
    }

    private enum CodingKeys: String, CodingKey {
        case id, issuer, name, algorithm, digits, period, createdAt
    }
}
