// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Only2FACore
import Testing

struct OTPAuthURLTests {
    @Test func parsesFullURL() throws {
        let url = "otpauth://totp/GitHub:octocat?secret=JBSWY3DPEHPK3PXP&issuer=GitHub&algorithm=SHA256&digits=8&period=60"
        let parsed = try OTPAuthURL.parse(url)

        #expect(parsed.issuer == "GitHub")
        #expect(parsed.name == "octocat")
        #expect(parsed.secret == "JBSWY3DPEHPK3PXP")
        #expect(parsed.algorithm == .sha256)
        #expect(parsed.digits == 8)
        #expect(parsed.period == 60)
    }

    @Test func defaultsMatchRFC() throws {
        let parsed = try OTPAuthURL.parse("otpauth://totp/Example:me?secret=JBSWY3DPEHPK3PXP")
        #expect(parsed.algorithm == .sha1)
        #expect(parsed.digits == 6)
        #expect(parsed.period == 30)
    }

    @Test func issuerFallsBackToLabelPrefix() throws {
        let parsed = try OTPAuthURL.parse("otpauth://totp/ACME%20Co:john.doe@example.com?secret=JBSWY3DPEHPK3PXP")
        #expect(parsed.issuer == "ACME Co")
        #expect(parsed.name == "john.doe@example.com")
    }

    @Test func queryIssuerWinsOverLabelPrefix() throws {
        let parsed = try OTPAuthURL.parse("otpauth://totp/Old:me?secret=JBSWY3DPEHPK3PXP&issuer=New")
        #expect(parsed.issuer == "New")
        #expect(parsed.name == "me")
    }

    @Test func acceptsBareSecretAndNormalizes() throws {
        let parsed = try OTPAuthURL.parse("  jbsw y3dp-ehpk 3pxp \n")
        #expect(parsed.secret == "JBSWY3DPEHPK3PXP")
        #expect(parsed.issuer.isEmpty)
        #expect(parsed.name.isEmpty)
    }

    @Test func rejectsEmptyInput() {
        #expect(throws: OTPAuthURL.ParseError.emptyInput) {
            try OTPAuthURL.parse("   ")
        }
    }

    @Test func rejectsHOTP() {
        #expect(throws: OTPAuthURL.ParseError.unsupportedType("HOTP")) {
            try OTPAuthURL.parse("otpauth://hotp/Example:me?secret=JBSWY3DPEHPK3PXP&counter=1")
        }
    }

    @Test func rejectsNonOTPURL() {
        #expect(throws: OTPAuthURL.ParseError.unsupportedScheme) {
            try OTPAuthURL.parse("https://example.com")
        }
    }

    @Test func rejectsMissingSecret() {
        #expect(throws: OTPAuthURL.ParseError.missingSecret) {
            try OTPAuthURL.parse("otpauth://totp/Example:me")
        }
    }

    @Test func rejectsInvalidSecret() {
        #expect(throws: OTPAuthURL.ParseError.invalidSecret) {
            try OTPAuthURL.parse("not base32 !!!")
        }
    }

    @Test func rejectsOutOfRangeDigits() {
        #expect(throws: OTPAuthURL.ParseError.invalidDigits) {
            try OTPAuthURL.parse("otpauth://totp/Example:me?secret=JBSWY3DPEHPK3PXP&digits=9")
        }
    }

    @Test func rejectsUnsupportedAlgorithm() {
        #expect(throws: OTPAuthURL.ParseError.invalidAlgorithm) {
            try OTPAuthURL.parse("otpauth://totp/Example:me?secret=JBSWY3DPEHPK3PXP&algorithm=MD5")
        }
    }
}
