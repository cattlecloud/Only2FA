// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "core/account.hpp"
#include "core/account_codec.hpp"

#include <glib.h>
#include <gtest/gtest.h>

#include <chrono>
#include <string>

namespace only2fa {
namespace {

Account sampleAccount() {
    Account account;
    account.id = "7e8b9a2c-4f2d-4e76-9e59-30d3b6d8d7b1";
    account.issuer = "Example Co";
    account.name = "alice@example.com";
    account.secret = "JBSWY3DPEHPK3PXP";
    account.algorithm = Algorithm::Sha256;
    account.digits = 8;
    account.period = 60;
    account.createdAt = std::chrono::system_clock::time_point(std::chrono::seconds(1700000000));
    return account;
}

TEST(Account, GeneratesValidUniqueIds) {
    const std::string first = newAccountId();
    const std::string second = newAccountId();
    EXPECT_TRUE(g_uuid_string_is_valid(first.c_str())) << first;
    EXPECT_TRUE(g_uuid_string_is_valid(second.c_str())) << second;
    EXPECT_NE(first, second);
}

TEST(Account, UsesIssuerAsTitleAndNameAsSubtitle) {
    auto account = sampleAccount();
    EXPECT_EQ(account.title(), "Example Co");
    EXPECT_EQ(account.subtitle(), "alice@example.com");

    account.issuer.clear();
    EXPECT_EQ(account.title(), "alice@example.com");
    EXPECT_EQ(account.subtitle(), "");
}

TEST(Account, FormatsCodesInTwoHalves) {
    EXPECT_EQ(formatCode("123456"), "123 456");
    EXPECT_EQ(formatCode("12345678"), "1234 5678");
    EXPECT_EQ(formatCode("1234567"), "123 4567");
    EXPECT_EQ(formatCode("12345"), "12345");
    EXPECT_EQ(formatCode(""), "");
}

TEST(Account, AlgorithmSpellingsRoundTrip) {
    for (const auto algorithm : {Algorithm::Sha1, Algorithm::Sha256, Algorithm::Sha512}) {
        EXPECT_EQ(algorithmFromKey(algorithmKey(algorithm)), algorithm);
    }
    EXPECT_EQ(algorithmLabel(Algorithm::Sha1), "SHA-1");
    EXPECT_EQ(algorithmLabel(Algorithm::Sha256), "SHA-256");
    EXPECT_EQ(algorithmLabel(Algorithm::Sha512), "SHA-512");
    EXPECT_FALSE(algorithmFromKey("MD5").has_value());
}

TEST(AccountCodec, RoundTripsCompleteAccount) {
    const auto account = sampleAccount();
    const auto encoded = encodeAccount(account);
    const auto decoded = decodeAccount(encoded);
    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->id, account.id);
    EXPECT_EQ(decoded->issuer, account.issuer);
    EXPECT_EQ(decoded->name, account.name);
    EXPECT_EQ(decoded->secret, account.secret);
    EXPECT_EQ(decoded->algorithm, account.algorithm);
    EXPECT_EQ(decoded->digits, account.digits);
    EXPECT_EQ(decoded->period, account.period);
    EXPECT_EQ(decoded->createdAt, account.createdAt);
}

TEST(AccountCodec, RoundTripsEmptyNamesAndAllAlgorithms) {
    for (const auto algorithm : {Algorithm::Sha1, Algorithm::Sha256, Algorithm::Sha512}) {
        Account account = sampleAccount();
        account.issuer.clear();
        account.name.clear();
        account.algorithm = algorithm;
        account.digits = 6;
        account.period = 30;
        const auto decoded = decodeAccount(encodeAccount(account));
        ASSERT_TRUE(decoded.has_value());
        EXPECT_EQ(decoded->issuer, "");
        EXPECT_EQ(decoded->name, "");
        EXPECT_EQ(decoded->algorithm, algorithm);
    }
}

TEST(AccountCodec, RejectsTruncatedAndGarbagePayloads) {
    const auto encoded = encodeAccount(sampleAccount());
    EXPECT_FALSE(decodeAccount("").has_value());
    EXPECT_FALSE(decodeAccount("not a variant").has_value());
    EXPECT_FALSE(decodeAccount(encoded.substr(0, encoded.size() - 1)).has_value());
    std::string modified = encoded;
    modified[0] ^= 0x5a;
    EXPECT_FALSE(decodeAccount(modified).has_value());
}

TEST(AccountCodec, IgnoresNewerPayloadVersions) {
    GVariant* raw = g_variant_ref_sink(g_variant_new(
        "(usssssiix)",
        static_cast<guint32>(kAccountPayloadVersion + 1),
        "7e8b9a2c-4f2d-4e76-9e59-30d3b6d8d7b1",
        "Example",
        "alice",
        "JBSWY3DPEHPK3PXP",
        "SHA1",
        6,
        30,
        static_cast<gint64>(1700000000)));
    std::string payload(g_variant_get_size(raw), '\0');
    g_variant_store(raw, payload.data());
    g_variant_unref(raw);
    EXPECT_FALSE(decodeAccount(payload).has_value());
}

}  // namespace
}  // namespace only2fa
