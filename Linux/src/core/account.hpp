// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <string_view>

namespace only2fa {

enum class Algorithm {
    Sha1,
    Sha256,
    Sha512,
};

/// The persisted spelling of an algorithm ("SHA1", "SHA256", "SHA512").
std::string_view algorithmKey(Algorithm algorithm);

/// The human-facing spelling of an algorithm ("SHA-1", "SHA-256", "SHA-512").
std::string_view algorithmLabel(Algorithm algorithm);

std::optional<Algorithm> algorithmFromKey(std::string_view key);

struct Account {
    std::string id;
    std::string issuer;
    std::string name;
    // Normalized RFC 4648 Base32. Never included in persisted records outside
    // the keyring secret payload.
    std::string secret;
    Algorithm algorithm = Algorithm::Sha1;
    int digits = 6;
    int period = 30;
    std::chrono::system_clock::time_point createdAt = std::chrono::system_clock::now();

    std::string title() const;
    std::string subtitle() const;
};

/// Returns a random, lowercase RFC 4122 UUID.
std::string newAccountId();

/// Splits a code in half for display ("123456" -> "123 456"). Short values are
/// returned unchanged.
std::string formatCode(std::string_view code);

}  // namespace only2fa
