// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "account.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace only2fa {

/// Version of the keyring payload format. Older clients ignore payloads whose
/// version they do not understand instead of treating them as deletions.
inline constexpr std::uint32_t kAccountPayloadVersion = 1;

/// Serializes a complete account, including its secret, into the binary
/// payload stored as one Secret Service item.
std::string encodeAccount(const Account& account);

/// Decodes a payload produced by encodeAccount. Returns nullopt for malformed
/// data, unsupported versions, or semantically invalid accounts.
std::optional<Account> decodeAccount(std::string_view bytes);

}  // namespace only2fa
