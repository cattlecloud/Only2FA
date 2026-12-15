// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "account.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

namespace only2fa {

class OtpAuthError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/// Parsed content of the add-account form. Normally a bare Base32 secret; an
/// otpauth:// URL is accepted for compatibility with other authenticators.
struct OtpAuth {
    std::string issuer;
    std::string name;
    std::string secret;
    Algorithm algorithm = Algorithm::Sha1;
    int digits = 6;
    int period = 30;

    std::string summary() const;
};

/// Parses a bare setup key or an otpauth://totp/... URL.
/// Throws OtpAuthError with a user-facing message on failure.
OtpAuth parseOtpAuth(std::string_view raw);

}  // namespace only2fa
