// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "core/base32.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace only2fa {
namespace {

std::string text(const std::vector<std::uint8_t>& bytes) {
    return std::string(bytes.begin(), bytes.end());
}

TEST(Base32, DecodesRfc4648Vectors) {
    EXPECT_EQ(text(decodeBase32("")), "");
    EXPECT_EQ(text(decodeBase32("MY======")), "f");
    EXPECT_EQ(text(decodeBase32("MZXQ====")), "fo");
    EXPECT_EQ(text(decodeBase32("MZXW6===")), "foo");
    EXPECT_EQ(text(decodeBase32("MZXW6YQ=")), "foob");
    EXPECT_EQ(text(decodeBase32("MZXW6YTB")), "fooba");
    EXPECT_EQ(text(decodeBase32("MZXW6YTBOI======")), "foobar");
}

TEST(Base32, DecodesTotpSecret) {
    EXPECT_EQ(
        text(decodeBase32("JBSWY3DPEHPK3PXP")),
        std::string("Hello!\xde\xad\xbe\xef", 10));
}

TEST(Base32, IgnoresCaseSpacesHyphensAndPadding) {
    EXPECT_EQ(
        text(decodeBase32("jbsw y3dp-ehpk-3pxp")),
        text(decodeBase32("JBSWY3DPEHPK3PXP")));
    EXPECT_EQ(text(decodeBase32("MZ XW6===")), "foo");
}

TEST(Base32, RejectsInvalidCharacters) {
    for (const char* input : {"MZXW1", "MZXW8", "MZXW!", "MZ=X"}) {
        EXPECT_THROW(decodeBase32(input), Base32Error) << input;
    }
}

}  // namespace
}  // namespace only2fa
