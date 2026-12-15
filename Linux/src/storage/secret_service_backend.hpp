// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/vault.hpp"

namespace only2fa {

/// Stores each account as one item in the user's default Secret Service
/// collection (normally the GNOME Keyring login collection).
///
/// The item label is always "Only2FA". Its binary payload contains the account
/// fields and its secret; attributes contain only the service and account ID.
class SecretServiceBackend final : public VaultBackend {
public:
    void load(LoadCallback callback) override;
    void add(const Account& account, Callback callback) override;
    void remove(std::string_view account_id, Callback callback) override;
};

}  // namespace only2fa
