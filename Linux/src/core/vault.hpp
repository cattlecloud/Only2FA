// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "account.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace only2fa {

/// Asynchronous account storage. Callbacks are delivered on the caller's main
/// loop. An empty error optional means success.
class VaultBackend {
public:
    using LoadCallback =
        std::function<void(std::vector<Account>, std::optional<std::string>)>;
    using Callback = std::function<void(std::optional<std::string>)>;

    virtual ~VaultBackend() = default;

    virtual void load(LoadCallback callback) = 0;
    virtual void add(const Account& account, Callback callback) = 0;
    virtual void remove(std::string_view account_id, Callback callback) = 0;
};

}  // namespace only2fa
