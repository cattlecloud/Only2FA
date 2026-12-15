// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "account.hpp"

#include <chrono>
#include <stdexcept>
#include <string>
#include <string_view>

namespace only2fa {

class TotpError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/// A wall-clock instant with whole-second precision. Using seconds rather than
/// system_clock's nanosecond representation keeps RFC 6238 test vectors from
/// far-future timestamps representable.
using TimePoint = std::chrono::sys_time<std::chrono::seconds>;

/// Floors a system_clock instant to the whole second used by TOTP.
inline TimePoint toTimePoint(std::chrono::system_clock::time_point at) {
    return std::chrono::floor<std::chrono::seconds>(at);
}

inline TimePoint currentTimePoint() {
    return toTimePoint(std::chrono::system_clock::now());
}

/// Generates an RFC 6238 TOTP code using OpenSSL's HMAC implementation.
std::string totpCode(
    std::string_view secret,
    Algorithm algorithm = Algorithm::Sha1,
    int digits = 6,
    int period = 30,
    TimePoint at = currentTimePoint());

std::string totpCode(const Account& account, TimePoint at = currentTimePoint());

/// Whole seconds left in the current time step. At an exact step boundary the
/// full period is returned, matching the macOS implementation.
int secondsRemaining(int period, TimePoint at = currentTimePoint());

}  // namespace only2fa
