// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "account_store.hpp"

#include <algorithm>
#include <utility>

namespace only2fa {
namespace {

constexpr const char* kVaultUnavailable =
    "Only2FA couldn't read its system keyring vault. Make sure a Secret Service "
    "provider such as GNOME Keyring is installed and unlocked, then try again.";
constexpr const char* kAccountUnavailable =
    "Only2FA couldn't find that account in the system keyring vault.";
constexpr const char* kDuplicateAccount = "That setup key is already in your accounts.";

}  // namespace

AccountStore::AccountStore(VaultBackend& backend) : backend_(backend) {}

void AccountStore::setOnChanged(std::function<void()> callback) {
    on_changed_ = std::move(callback);
}

void AccountStore::notifyChanged() {
    if (on_changed_) {
        on_changed_();
    }
}

void AccountStore::sortAccounts(std::vector<Account>& accounts) {
    std::sort(accounts.begin(), accounts.end(), [](const Account& lhs, const Account& rhs) {
        if (lhs.createdAt != rhs.createdAt) {
            return lhs.createdAt < rhs.createdAt;
        }
        return lhs.id < rhs.id;
    });
}

void AccountStore::load() {
    const auto generation = ++load_generation_;
    state_ = State::Loading;
    error_.clear();
    notifyChanged();

    backend_.load([this, generation](
                      std::vector<Account> accounts, std::optional<std::string> error) {
        if (generation != load_generation_) {
            return;
        }
        if (error.has_value()) {
            accounts_.clear();
            error_ = *error;
            state_ = State::Failed;
            notifyChanged();
            return;
        }

        sortAccounts(accounts);
        accounts_ = std::move(accounts);
        error_.clear();
        state_ = State::Loaded;
        notifyChanged();
    });
}

void AccountStore::add(Account account, VaultBackend::Callback callback) {
    if (state_ != State::Loaded) {
        callback(std::string(kVaultUnavailable));
        return;
    }

    const auto duplicate = std::find_if(
        accounts_.begin(), accounts_.end(), [&account](const Account& existing) {
            return existing.secret == account.secret;
        });
    if (duplicate != accounts_.end()) {
        callback(std::string(kDuplicateAccount));
        return;
    }

    // Capture a copy rather than moving out of `account` inside the call: the
    // evaluation order of the first argument and the lambda capture is
    // unspecified, so a move could leave the backend with a moved-from account.
    backend_.add(account, [this, stored = account, callback = std::move(callback)](
                              std::optional<std::string> error) mutable {
        if (error.has_value()) {
            callback(std::move(error));
            return;
        }

        if (std::none_of(accounts_.begin(), accounts_.end(), [&stored](const Account& existing) {
                return existing.id == stored.id;
            })) {
            accounts_.push_back(std::move(stored));
            sortAccounts(accounts_);
            notifyChanged();
        }
        callback(std::nullopt);
    });
}

void AccountStore::remove(std::string_view account_id, VaultBackend::Callback callback) {
    if (state_ != State::Loaded) {
        callback(std::string(kVaultUnavailable));
        return;
    }

    const auto found = std::find_if(
        accounts_.begin(), accounts_.end(), [account_id](const Account& account) {
            return account.id == account_id;
        });
    if (found == accounts_.end()) {
        callback(std::string(kAccountUnavailable));
        return;
    }

    backend_.remove(account_id, [this, id = std::string(account_id), callback = std::move(callback)](
                                    std::optional<std::string> error) mutable {
        if (error.has_value()) {
            callback(std::move(error));
            return;
        }

        accounts_.erase(
            std::remove_if(accounts_.begin(), accounts_.end(), [&id](const Account& account) {
                return account.id == id;
            }),
            accounts_.end());
        notifyChanged();
        callback(std::nullopt);
    });
}

}  // namespace only2fa
