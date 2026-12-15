// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Foundation
import Only2FACore
import Testing

struct TOTPTests {
    // ASCII seeds from RFC 6238 appendix B, Base32-encoded.
    private let sha1Secret = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ"
    private let sha256Secret = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZA"
    private let sha512Secret = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNA"

    private let timestamps: [TimeInterval] = [
        59,
        1_111_111_109,
        1_111_111_111,
        1_234_567_890,
        2_000_000_000,
        20_000_000_000,
    ]

    @Test func rfc6238SHA1Vectors() throws {
        let expected = ["94287082", "07081804", "14050471", "89005924", "69279037", "65353130"]
        for (time, value) in zip(timestamps, expected) {
            let code = try TOTP.code(
                secret: sha1Secret,
                algorithm: .sha1,
                digits: 8,
                period: 30,
                at: Date(timeIntervalSince1970: time)
            )
            #expect(code == value, "SHA-1 at \(time)")
        }
    }

    @Test func rfc6238SHA256Vectors() throws {
        let expected = ["46119246", "68084774", "67062674", "91819424", "90698825", "77737706"]
        for (time, value) in zip(timestamps, expected) {
            let code = try TOTP.code(
                secret: sha256Secret,
                algorithm: .sha256,
                digits: 8,
                period: 30,
                at: Date(timeIntervalSince1970: time)
            )
            #expect(code == value, "SHA-256 at \(time)")
        }
    }

    @Test func rfc6238SHA512Vectors() throws {
        let expected = ["90693936", "25091201", "99943326", "93441116", "38618901", "47863826"]
        for (time, value) in zip(timestamps, expected) {
            let code = try TOTP.code(
                secret: sha512Secret,
                algorithm: .sha512,
                digits: 8,
                period: 30,
                at: Date(timeIntervalSince1970: time)
            )
            #expect(code == value, "SHA-512 at \(time)")
        }
    }

    @Test func sixDigitCode() throws {
        let code = try TOTP.code(secret: sha1Secret, digits: 6, at: Date(timeIntervalSince1970: 59))
        #expect(code == "287082")
    }

    @Test func secondsRemainingResetsAtBoundary() {
        #expect(TOTP.secondsRemaining(period: 30, at: Date(timeIntervalSince1970: 59)) == 1)
        #expect(TOTP.secondsRemaining(period: 30, at: Date(timeIntervalSince1970: 60)) == 30)
        #expect(TOTP.secondsRemaining(period: 30, at: Date(timeIntervalSince1970: 61)) == 29)
    }

    @Test func rejectsInvalidDigits() {
        #expect(throws: TOTPError.invalidDigits) {
            try TOTP.code(secret: sha1Secret, digits: 4)
        }
    }
}
