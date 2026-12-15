// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "vault.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace only2fa {

/// Holds the in-memory account list projected from the keyring vault.
///
/// The keyring is the source of truth. This object loads once at startup and
/// then applies its own successful mutations, so it never needs to poll.
class AccountStore {
public:
    enum class State {
        Idle,
        Loading,
        Loaded,
        Failed,
    };

    explicit AccountStore(VaultBackend& backend);

    void setOnChanged(std::function<void()> callback);

    /// Loads or reloads accounts. Results from superseded loads are ignored.
    void load();

    /// Adds an account unless its normalized secret is already present.
    /// The callback receives a user-facing error message on failure.
    void add(Account account, VaultBackend::Callback callback);

    /// Removes the account with the given ID. The callback receives a
    /// user-facing error message on failure.
    void remove(std::string_view account_id, VaultBackend::Callback callback);

    State state() const { return state_; }
    const std::string& errorMessage() const { return error_; }
    const std::vector<Account>& accounts() const { return accounts_; }

private:
    static void sortAccounts(std::vector<Account>& accounts);
    void notifyChanged();

    VaultBackend& backend_;
    std::vector<Account> accounts_;
    State state_ = State::Idle;
    std::string error_;
    std::function<void()> on_changed_;
    std::uint64_t load_generation_ = 0;
};

}  // namespace only2fa
