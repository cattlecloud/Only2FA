// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "secret_service_backend.hpp"

#include "core/account_codec.hpp"

#include <glib.h>
#include <libsecret/secret.h>

#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace only2fa {
namespace {

constexpr const char* kService = "net.cattlecloud.only2fa";
constexpr const char* kSchemaName = "net.cattlecloud.only2fa.Account";
constexpr const char* kItemLabel = "Only2FA";

constexpr const char* kReadError =
    "Only2FA couldn't read its system keyring vault. Make sure a Secret Service "
    "provider such as GNOME Keyring is installed and unlocked, then try again.";
constexpr const char* kWriteError =
    "Only2FA couldn't save that account to the system keyring. Make sure the "
    "keyring is unlocked, then try again.";
constexpr const char* kDeleteError =
    "Only2FA couldn't remove that account from the system keyring. Make sure the "
    "keyring is unlocked, then try again.";

const SecretSchema* accountSchema() {
    static const SecretSchema schema = [] {
        SecretSchema value{};
        value.name = kSchemaName;
        value.flags = SECRET_SCHEMA_NONE;
        value.attributes[0] = {"service", SECRET_SCHEMA_ATTRIBUTE_STRING};
        value.attributes[1] = {"account_id", SECRET_SCHEMA_ATTRIBUTE_STRING};
        return value;
    }();
    return &schema;
}

void wipe(std::string& value) {
    volatile char* data = value.data();
    for (std::size_t index = 0; index < value.size(); ++index) {
        data[index] = 0;
    }
}

GHashTable* attributesFor(std::string_view account_id) {
    GHashTable* attributes =
        g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    g_hash_table_insert(attributes, g_strdup("service"), g_strdup(kService));
    if (!account_id.empty()) {
        g_hash_table_insert(
            attributes, g_strdup("account_id"), g_strndup(account_id.data(), account_id.size()));
    }
    return attributes;
}

struct LoadOperation {
    explicit LoadOperation(VaultBackend::LoadCallback cb) : callback(std::move(cb)) {}
    VaultBackend::LoadCallback callback;
};

struct StatusOperation {
    explicit StatusOperation(VaultBackend::Callback cb) : callback(std::move(cb)) {}
    VaultBackend::Callback callback;
};

void onSearchFinished(GObject*, GAsyncResult* result, gpointer user_data) {
    std::unique_ptr<LoadOperation> operation(static_cast<LoadOperation*>(user_data));

    GError* error = nullptr;
    GList* items = secret_password_search_finish(result, &error);
    if (error != nullptr) {
        g_warning("keyring search failed: %s", error->message);
        g_error_free(error);
        operation->callback({}, std::string(kReadError));
        return;
    }

    std::vector<Account> accounts;
    for (GList* node = items; node != nullptr; node = node->next) {
        auto* item = SECRET_ITEM(node->data);
        GHashTable* attributes = secret_item_get_attributes(item);
        const auto* service =
            static_cast<const char*>(g_hash_table_lookup(attributes, "service"));
        const auto* account_id =
            static_cast<const char*>(g_hash_table_lookup(attributes, "account_id"));

        const bool ours = service != nullptr && std::strcmp(service, kService) == 0 &&
                          account_id != nullptr && g_uuid_string_is_valid(account_id);
        g_hash_table_unref(attributes);
        if (!ours) {
            continue;
        }

        SecretValue* secret_value = secret_item_get_secret(item);
        if (secret_value == nullptr) {
            continue;
        }
        gsize length = 0;
        const gchar* bytes = secret_value_get(secret_value, &length);
        if (bytes == nullptr || length == 0) {
            continue;
        }

        auto account = decodeAccount(std::string_view(bytes, length));
        if (account.has_value()) {
            accounts.push_back(std::move(*account));
        } else {
            g_warning("ignoring an unreadable or newer Only2FA keyring item");
        }
    }
    g_list_free_full(items, g_object_unref);

    operation->callback(std::move(accounts), std::nullopt);
}

void onStored(GObject*, GAsyncResult* result, gpointer user_data) {
    std::unique_ptr<StatusOperation> operation(static_cast<StatusOperation*>(user_data));

    GError* error = nullptr;
    const gboolean stored = secret_password_store_finish(result, &error);
    if (!stored || error != nullptr) {
        if (error != nullptr) {
            g_warning("keyring store failed: %s", error->message);
            g_error_free(error);
        }
        operation->callback(std::string(kWriteError));
        return;
    }
    operation->callback(std::nullopt);
}

void onCleared(GObject*, GAsyncResult* result, gpointer user_data) {
    std::unique_ptr<StatusOperation> operation(static_cast<StatusOperation*>(user_data));

    GError* error = nullptr;
    (void)secret_password_clear_finish(result, &error);
    if (error != nullptr) {
        g_warning("keyring clear failed: %s", error->message);
        g_error_free(error);
        operation->callback(std::string(kDeleteError));
        return;
    }
    // Removing an item that is already gone is not an error.
    operation->callback(std::nullopt);
}

}  // namespace

void SecretServiceBackend::load(LoadCallback callback) {
    auto* operation = new LoadOperation(std::move(callback));

    // Passing no schema searches by the explicit service attribute only, so
    // unknown or future items under our service are discovered and ignored
    // rather than mistaken for something this version can delete.
    GHashTable* attributes = attributesFor({});
    secret_password_searchv(
        nullptr,
        attributes,
        static_cast<SecretSearchFlags>(SECRET_SEARCH_ALL | SECRET_SEARCH_UNLOCK |
                                     SECRET_SEARCH_LOAD_SECRETS),
        nullptr,
        onSearchFinished,
        operation);
    g_hash_table_unref(attributes);
}

void SecretServiceBackend::add(const Account& account, Callback callback) {
    std::string payload = encodeAccount(account);
    SecretValue* value =
        secret_value_new(payload.data(), static_cast<gssize>(payload.size()),
                         "application/octet-stream");
    wipe(payload);

    GHashTable* attributes = attributesFor(account.id);
    auto* operation = new StatusOperation(std::move(callback));
    secret_password_storev_binary(
        accountSchema(),
        attributes,
        SECRET_COLLECTION_DEFAULT,
        kItemLabel,
        value,
        nullptr,
        onStored,
        operation);
    g_hash_table_unref(attributes);
    secret_value_unref(value);
}

void SecretServiceBackend::remove(std::string_view account_id, Callback callback) {
    GHashTable* attributes = attributesFor(account_id);
    auto* operation = new StatusOperation(std::move(callback));
    secret_password_clearv(
        accountSchema(),
        attributes,
        nullptr,
        onCleared,
        operation);
    g_hash_table_unref(attributes);
}

}  // namespace only2fa
