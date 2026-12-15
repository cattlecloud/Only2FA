// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace only2fa {

class Base32Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/// Decodes RFC 4648 Base32 for TOTP secrets.
///
/// Decoding is case-insensitive and ignores spaces, hyphens, and padding.
/// Trailing bits are discarded, as RFC 4648 permits. Non-ignored characters
/// after padding are rejected.
std::vector<std::uint8_t> decodeBase32(std::string_view input);

}  // namespace only2fa
