// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "core/account.hpp"
#include "core/totp.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <string>

namespace only2fa {
namespace {

TimePoint at(std::int64_t seconds) {
    return TimePoint(std::chrono::seconds(seconds));
}

constexpr const char* kSha1Secret = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ";
constexpr const char* kSha256Secret =
    "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZA";
constexpr const char* kSha512Secret =
    "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBV"
    "GY3TQOJQGEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ"
    "GEZDGNBVGY3TQOJQGEZDGNA";

TEST(Totp, MatchesRfc6238Sha1Vectors) {
    struct Vector {
        std::int64_t time;
        const char* code;
    };
    const Vector vectors[] = {
        {59, "94287082"},
        {1111111109, "07081804"},
        {1111111111, "14050471"},
        {1234567890, "89005924"},
        {2000000000, "69279037"},
        {20000000000, "65353130"},
    };
    for (const auto& vector : vectors) {
        EXPECT_EQ(totpCode(kSha1Secret, Algorithm::Sha1, 8, 30, at(vector.time)), vector.code);
        EXPECT_EQ(
            totpCode(kSha1Secret, Algorithm::Sha1, 6, 30, at(vector.time)),
            std::string(vector.code).substr(2));
    }
}

TEST(Totp, MatchesRfc6238Sha256Vectors) {
    EXPECT_EQ(totpCode(kSha256Secret, Algorithm::Sha256, 8, 30, at(59)), "46119246");
    EXPECT_EQ(totpCode(kSha256Secret, Algorithm::Sha256, 8, 30, at(1111111109)), "68084774");
    EXPECT_EQ(totpCode(kSha256Secret, Algorithm::Sha256, 8, 30, at(1234567890)), "91819424");
    EXPECT_EQ(totpCode(kSha256Secret, Algorithm::Sha256, 8, 30, at(20000000000)), "77737706");
}

TEST(Totp, MatchesRfc6238Sha512Vectors) {
    EXPECT_EQ(totpCode(kSha512Secret, Algorithm::Sha512, 8, 30, at(59)), "90693936");
    EXPECT_EQ(totpCode(kSha512Secret, Algorithm::Sha512, 8, 30, at(1111111109)), "25091201");
    EXPECT_EQ(totpCode(kSha512Secret, Algorithm::Sha512, 8, 30, at(1234567890)), "93441116");
    EXPECT_EQ(totpCode(kSha512Secret, Algorithm::Sha512, 8, 30, at(20000000000)), "47863826");
}

TEST(Totp, UsesAccountFieldsAndCustomPeriod) {
    Account account;
    account.secret = kSha1Secret;
    account.algorithm = Algorithm::Sha1;
    account.digits = 8;
    account.period = 60;
    // With a 60-second period, times 0 through 59 share counter 0 and are
    // independent of the standard 30-second RFC vector.
    EXPECT_EQ(totpCode(account, at(0)), "84755224");
    EXPECT_EQ(totpCode(account, at(59)), "84755224");
    EXPECT_EQ(totpCode(account, at(60)), "94287082");
    EXPECT_EQ(totpCode(account, at(119)), "94287082");
    EXPECT_NE(totpCode(account, at(120)), "94287082");
}

TEST(Totp, CountsDownWholeSeconds) {
    EXPECT_EQ(secondsRemaining(30, at(0)), 30);
    EXPECT_EQ(secondsRemaining(30, at(1)), 29);
    EXPECT_EQ(secondsRemaining(30, at(59)), 1);
    EXPECT_EQ(secondsRemaining(30, at(60)), 30);
    EXPECT_EQ(secondsRemaining(60, at(61)), 59);
    EXPECT_EQ(secondsRemaining(0, at(61)), 1);
}

TEST(Totp, RejectsInvalidInput) {
    EXPECT_THROW(totpCode("", Algorithm::Sha1, 6, 30, at(0)), TotpError);
    EXPECT_THROW(totpCode("!", Algorithm::Sha1, 6, 30, at(0)), TotpError);
    EXPECT_THROW(totpCode(kSha1Secret, Algorithm::Sha1, 5, 30, at(0)), TotpError);
    EXPECT_THROW(totpCode(kSha1Secret, Algorithm::Sha1, 9, 30, at(0)), TotpError);
    EXPECT_THROW(totpCode(kSha1Secret, Algorithm::Sha1, 6, 0, at(0)), TotpError);
}

}  // namespace
}  // namespace only2fa
