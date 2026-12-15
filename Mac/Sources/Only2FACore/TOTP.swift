// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import CryptoKit
import Foundation

public enum TOTPError: LocalizedError, Equatable, Sendable {
    case emptySecret
    case invalidDigits
    case invalidPeriod

    public var errorDescription: String? {
        switch self {
        case .emptySecret: return "The secret is empty."
        case .invalidDigits: return "TOTP digits must be between 6 and 8."
        case .invalidPeriod: return "TOTP period must be a positive number of seconds."
        }
    }
}

/// RFC 6238 TOTP over CryptoKit's HMAC implementation.
public enum TOTP {
    public static func code(for account: Account, at date: Date = .now) throws -> String {
        try code(
            secret: account.secret,
            algorithm: account.algorithm,
            digits: account.digits,
            period: account.period,
            at: date
        )
    }

    public static func code(
        secret: String,
        algorithm: Account.Algorithm = .sha1,
        digits: Int = 6,
        period: Int = 30,
        at date: Date = .now
    ) throws -> String {
        guard (6...8).contains(digits) else { throw TOTPError.invalidDigits }
        guard period > 0 else { throw TOTPError.invalidPeriod }

        let keyData = try Base32.decode(secret)
        guard !keyData.isEmpty else { throw TOTPError.emptySecret }

        let seconds = max(0, date.timeIntervalSince1970)
        let counter = UInt64(seconds / Double(period))
        let message = withUnsafeBytes(of: counter.bigEndian) { Data($0) }
        let key = SymmetricKey(data: keyData)

        let digest: [UInt8]
        switch algorithm {
        case .sha1:
            digest = Array(HMAC<Insecure.SHA1>.authenticationCode(for: message, using: key))
        case .sha256:
            digest = Array(HMAC<SHA256>.authenticationCode(for: message, using: key))
        case .sha512:
            digest = Array(HMAC<SHA512>.authenticationCode(for: message, using: key))
        }

        // Dynamic truncation, RFC 4226 section 5.3.
        let offset = Int(digest[digest.count - 1] & 0x0f)
        let truncated = (UInt32(digest[offset] & 0x7f) << 24)
            | (UInt32(digest[offset + 1]) << 16)
            | (UInt32(digest[offset + 2]) << 8)
            | UInt32(digest[offset + 3])

        var modulus: UInt32 = 1
        for _ in 0..<digits { modulus *= 10 }

        let value = truncated % modulus
        return String(format: "%0\(digits)d", Int(value))
    }

    /// Whole seconds left in the current time step.
    public static func secondsRemaining(period: Int, at date: Date = .now) -> Int {
        let period = max(period, 1)
        let seconds = max(0, Int(date.timeIntervalSince1970))
        let elapsed = seconds % period
        return elapsed == 0 ? period : period - elapsed
    }
}
