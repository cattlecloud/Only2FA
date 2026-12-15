// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "core/otpauth.hpp"

#include <gtest/gtest.h>

#include <string>

namespace only2fa {
namespace {

constexpr const char* kSecret = "JBSWY3DPEHPK3PXP";

std::string parseError(std::string_view input) {
    try {
        (void)parseOtpAuth(input);
    } catch (const OtpAuthError& error) {
        return error.what();
    }
    return {};
}

TEST(OtpAuth, ParsesBareSecret) {
    const auto value = parseOtpAuth("  jbsw y3dp-ehpk-3pxp=\n");
    EXPECT_EQ(value.issuer, "");
    EXPECT_EQ(value.name, "");
    EXPECT_EQ(value.secret, kSecret);
    EXPECT_EQ(value.algorithm, Algorithm::Sha1);
    EXPECT_EQ(value.digits, 6);
    EXPECT_EQ(value.period, 30);
}

TEST(OtpAuth, RejectsEmptyAndInvalidSecrets) {
    EXPECT_EQ(parseError(""), "Paste a setup key.");
    EXPECT_EQ(parseError("   \n"), "Paste a setup key.");
    EXPECT_EQ(parseError("not-a-secret!"), "That setup key isn't valid.");
    EXPECT_EQ(parseError("A"), "That setup key isn't valid.");
}

TEST(OtpAuth, RejectsUnsupportedSchemes) {
    EXPECT_EQ(
        parseError("https://example.com/setup"),
        "That doesn't look like a setup key or setup link.");
}

TEST(OtpAuth, ParsesCompleteUrl) {
    const auto value = parseOtpAuth(
        "otpauth://totp/ACME%20Co:john.doe%40email.com?secret="
        "HXDMVJECJJWSRB3HWIZR4IFUGFTMXBOZ&issuer=ACME%20Co&algorithm=SHA256&digits=8&period=60");
    EXPECT_EQ(value.issuer, "ACME Co");
    EXPECT_EQ(value.name, "john.doe@email.com");
    EXPECT_EQ(value.secret, "HXDMVJECJJWSRB3HWIZR4IFUGFTMXBOZ");
    EXPECT_EQ(value.algorithm, Algorithm::Sha256);
    EXPECT_EQ(value.digits, 8);
    EXPECT_EQ(value.period, 60);
    EXPECT_EQ(value.summary(), "SHA-256 \u00b7 8 digits \u00b7 60s");
}

TEST(OtpAuth, DerivesIssuerFromLabelWhenQueryIssuerIsAbsent) {
    const auto value = parseOtpAuth(
        "otpauth://totp/Example%20Co:alice%40example.com?secret=JBSWY3DPEHPK3PXP");
    EXPECT_EQ(value.issuer, "Example Co");
    EXPECT_EQ(value.name, "alice@example.com");
}

TEST(OtpAuth, QueryIssuerWinsOverLabelPrefix) {
    const auto value = parseOtpAuth(
        "otpauth://totp/Old:alice?secret=JBSWY3DPEHPK3PXP&issuer=New");
    EXPECT_EQ(value.issuer, "New");
    EXPECT_EQ(value.name, "alice");
}

TEST(OtpAuth, AcceptsNameOnlyUrlsAndCaseInsensitiveParts) {
    const auto value = parseOtpAuth(
        "OTPAUTH://TOTP/alice?SECRET=jbsw%20y3dp%20ehpk%203pxp&ISSUER=Example&ALGORITHM=sha-512");
    EXPECT_EQ(value.issuer, "Example");
    EXPECT_EQ(value.name, "alice");
    EXPECT_EQ(value.secret, kSecret);
    EXPECT_EQ(value.algorithm, Algorithm::Sha512);
}

TEST(OtpAuth, UsesFirstQueryValueAndDefaults) {
    const auto value = parseOtpAuth(
        "otpauth://totp/alice?secret=JBSWY3DPEHPK3PXP&secret=GEZDGNBVGY3TQOJQ&digits=7");
    EXPECT_EQ(value.secret, kSecret);
    EXPECT_EQ(value.digits, 7);
    EXPECT_EQ(value.period, 30);
}

TEST(OtpAuth, DecodesPercentEncodedColonInLabel) {
    const auto value = parseOtpAuth(
        "otpauth://totp/Example%3Aalice?secret=JBSWY3DPEHPK3PXP");
    EXPECT_EQ(value.issuer, "Example");
    EXPECT_EQ(value.name, "alice");
}

TEST(OtpAuth, ReportsUrlErrors) {
    EXPECT_EQ(
        parseError("otpauth://hotp/alice?secret=JBSWY3DPEHPK3PXP&counter=1"),
        "Only TOTP accounts are supported, not HOTP.");
    EXPECT_EQ(
        parseError("otpauth://totp/alice?issuer=Example"),
        "That setup link is missing its key.");
    EXPECT_EQ(
        parseError("otpauth://totp/alice?secret=JBSWY3DPEHPK3PXP&algorithm=MD5"),
        "Only SHA-1, SHA-256, and SHA-512 are supported.");
    EXPECT_EQ(
        parseError("otpauth://totp/alice?secret=JBSWY3DPEHPK3PXP&digits=5"),
        "Digits must be between 6 and 8.");
    EXPECT_EQ(
        parseError("otpauth://totp/alice?secret=JBSWY3DPEHPK3PXP&digits=6x"),
        "Digits must be between 6 and 8.");
    EXPECT_EQ(
        parseError("otpauth://totp/alice?secret=JBSWY3DPEHPK3PXP&period=0"),
        "The period must be between 1 and 600 seconds.");
    EXPECT_EQ(
        parseError("otpauth://totp/alice?secret=JBSWY3DPEHPK3PXP&period=601"),
        "The period must be between 1 and 600 seconds.");
    EXPECT_EQ(
        parseError("otpauth://totp/alice?secret=not-valid!"),
        "That setup key isn't valid.");
}

}  // namespace
}  // namespace only2fa
