// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "core/account_store.hpp"
#include "core/totp.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace only2fa {
namespace {

Account makeAccount(std::string id, std::string secret, std::int64_t created = 0) {
    Account account;
    account.id = std::move(id);
    account.issuer = "Issuer " + account.id;
    account.secret = std::move(secret);
    account.createdAt = TimePoint(std::chrono::seconds(created));
    return account;
}

class MemoryBackend final : public VaultBackend {
public:
    std::vector<Account> items;
    std::optional<std::string> load_error;
    std::optional<std::string> add_error;
    std::optional<std::string> remove_error;
    int load_calls = 0;
    int add_calls = 0;
    int remove_calls = 0;

    void load(LoadCallback callback) override {
        ++load_calls;
        if (load_error.has_value()) {
            callback({}, load_error);
        } else {
            callback(items, std::nullopt);
        }
    }

    void add(const Account& account, Callback callback) override {
        ++add_calls;
        if (add_error.has_value()) {
            callback(add_error);
            return;
        }
        items.push_back(account);
        callback(std::nullopt);
    }

    void remove(std::string_view account_id, Callback callback) override {
        ++remove_calls;
        if (remove_error.has_value()) {
            callback(remove_error);
            return;
        }
        items.erase(
            std::remove_if(items.begin(), items.end(), [&](const Account& account) {
                return account.id == account_id;
            }),
            items.end());
        callback(std::nullopt);
    }
};

class DeferredBackend final : public VaultBackend {
public:
    std::vector<LoadCallback> loads;
    void load(LoadCallback callback) override { loads.push_back(std::move(callback)); }
    void add(const Account&, Callback callback) override { callback(std::nullopt); }
    void remove(std::string_view, Callback callback) override { callback(std::nullopt); }
};

TEST(AccountStore, LoadsAndSortsAccounts) {
    MemoryBackend backend;
    backend.items = {
        makeAccount("b", "JBSWY3DPEHPK3PXP", 20),
        makeAccount("a", "GEZDGNBVGY3TQOJQ", 10),
    };
    AccountStore store(backend);
    int changes = 0;
    store.setOnChanged([&] { ++changes; });

    store.load();
    EXPECT_EQ(store.state(), AccountStore::State::Loaded);
    ASSERT_EQ(store.accounts().size(), 2U);
    EXPECT_EQ(store.accounts()[0].id, "a");
    EXPECT_EQ(store.accounts()[1].id, "b");
    EXPECT_GE(changes, 2);
}

TEST(AccountStore, HidesFalseEmptyStateWhileLoading) {
    DeferredBackend backend;
    AccountStore store(backend);
    store.load();
    EXPECT_EQ(store.state(), AccountStore::State::Loading);
    EXPECT_TRUE(store.accounts().empty());
}

TEST(AccountStore, IgnoresSupersededLoadResults) {
    DeferredBackend backend;
    AccountStore store(backend);
    store.load();
    store.load();
    ASSERT_EQ(backend.loads.size(), 2U);

    backend.loads[1]({makeAccount("new", "JBSWY3DPEHPK3PXP")}, std::nullopt);
    backend.loads[0]({makeAccount("stale", "GEZDGNBVGY3TQOJQ")}, std::nullopt);
    ASSERT_EQ(store.accounts().size(), 1U);
    EXPECT_EQ(store.accounts()[0].id, "new");
}

TEST(AccountStore, RepresentsLoadFailureAndCanRetry) {
    MemoryBackend backend;
    backend.load_error = "keyring unavailable";
    AccountStore store(backend);
    store.load();
    EXPECT_EQ(store.state(), AccountStore::State::Failed);
    EXPECT_EQ(store.errorMessage(), "keyring unavailable");

    backend.load_error.reset();
    backend.items = {makeAccount("a", "JBSWY3DPEHPK3PXP")};
    store.load();
    EXPECT_EQ(store.state(), AccountStore::State::Loaded);
    EXPECT_EQ(store.errorMessage(), "");
    ASSERT_EQ(store.accounts().size(), 1U);
}

TEST(AccountStore, AddsAccountAndRejectsDuplicateSecret) {
    MemoryBackend backend;
    AccountStore store(backend);
    store.load();

    std::optional<std::string> first_error = "not called";
    store.add(makeAccount("a", "JBSWY3DPEHPK3PXP"), [&](std::optional<std::string> error) {
        first_error = std::move(error);
    });
    ASSERT_FALSE(first_error.has_value());
    ASSERT_EQ(store.accounts().size(), 1U);
    EXPECT_EQ(backend.add_calls, 1);
    ASSERT_EQ(backend.items.size(), 1U);
    ASSERT_EQ(store.accounts().size(), 1U);
    // The backend must receive the complete account, not a moved-from one.
    EXPECT_EQ(backend.items[0].id, "a");
    EXPECT_EQ(backend.items[0].issuer, "Issuer a");
    EXPECT_EQ(backend.items[0].secret, "JBSWY3DPEHPK3PXP");
    EXPECT_EQ(store.accounts()[0].issuer, "Issuer a");
    EXPECT_EQ(store.accounts()[0].secret, "JBSWY3DPEHPK3PXP");

    std::optional<std::string> duplicate_error;
    store.add(makeAccount("b", "JBSWY3DPEHPK3PXP"), [&](std::optional<std::string> error) {
        duplicate_error = std::move(error);
    });
    ASSERT_TRUE(duplicate_error.has_value());
    EXPECT_EQ(*duplicate_error, "That setup key is already in your accounts.");
    EXPECT_EQ(backend.add_calls, 1);
    EXPECT_EQ(store.accounts().size(), 1U);
}

TEST(AccountStore, KeepsListUnchangedWhenAddFails) {
    MemoryBackend backend;
    backend.add_error = "write failed";
    AccountStore store(backend);
    store.load();

    std::optional<std::string> error;
    store.add(makeAccount("a", "JBSWY3DPEHPK3PXP"), [&](std::optional<std::string> value) {
        error = std::move(value);
    });
    ASSERT_TRUE(error.has_value());
    EXPECT_EQ(*error, "write failed");
    EXPECT_TRUE(store.accounts().empty());
}

TEST(AccountStore, RemovesExistingAccountAndReportsMissingAccount) {
    MemoryBackend backend;
    backend.items = {makeAccount("a", "JBSWY3DPEHPK3PXP")};
    AccountStore store(backend);
    store.load();

    std::optional<std::string> error = "not called";
    store.remove("missing", [&](std::optional<std::string> value) {
        error = std::move(value);
    });
    ASSERT_TRUE(error.has_value());
    EXPECT_NE(error->find("couldn't find that account"), std::string::npos);
    EXPECT_EQ(backend.remove_calls, 0);

    error = "not called";
    store.remove("a", [&](std::optional<std::string> value) {
        error = std::move(value);
    });
    EXPECT_FALSE(error.has_value());
    EXPECT_TRUE(store.accounts().empty());
    EXPECT_EQ(backend.remove_calls, 1);
    EXPECT_TRUE(backend.items.empty());
}

TEST(AccountStore, KeepsAccountWhenRemoveFails) {
    MemoryBackend backend;
    backend.items = {makeAccount("a", "JBSWY3DPEHPK3PXP")};
    backend.remove_error = "delete failed";
    AccountStore store(backend);
    store.load();

    std::optional<std::string> error;
    store.remove("a", [&](std::optional<std::string> value) {
        error = std::move(value);
    });
    ASSERT_TRUE(error.has_value());
    EXPECT_EQ(*error, "delete failed");
    ASSERT_EQ(store.accounts().size(), 1U);
}

TEST(AccountStore, RejectsMutationsBeforeLoadCompletes) {
    DeferredBackend backend;
    AccountStore store(backend);
    std::optional<std::string> add_error = "not called";
    store.add(makeAccount("a", "JBSWY3DPEHPK3PXP"), [&](std::optional<std::string> value) {
        add_error = std::move(value);
    });
    ASSERT_TRUE(add_error.has_value());
    EXPECT_NE(add_error->find("couldn't read"), std::string::npos);
}

}  // namespace
}  // namespace only2fa
