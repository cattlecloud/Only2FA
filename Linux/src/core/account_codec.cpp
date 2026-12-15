// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "account_codec.hpp"

#include "base32.hpp"

#include <glib.h>

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace only2fa {
namespace {

struct VariantDeleter {
    void operator()(GVariant* value) const { g_variant_unref(value); }
};

using VariantPtr = std::unique_ptr<GVariant, VariantDeleter>;

// (version, id, issuer, name, secret, algorithm, digits, period, created_at)
constexpr const gchar* kPayloadType = "(usssssiix)";

std::string stringFromVariant(GVariant* value) {
    gsize length = 0;
    const gchar* text = g_variant_get_string(value, &length);
    if (text == nullptr) {
        return std::string();
    }
    return std::string(text, length);
}

}  // namespace

std::string encodeAccount(const Account& account) {
    const auto created = std::chrono::duration_cast<std::chrono::seconds>(
                             account.createdAt.time_since_epoch())
                             .count();
    const std::string algorithm(algorithmKey(account.algorithm));
    GVariant* raw = g_variant_ref_sink(g_variant_new(
        kPayloadType,
        static_cast<guint32>(kAccountPayloadVersion),
        account.id.c_str(),
        account.issuer.c_str(),
        account.name.c_str(),
        account.secret.c_str(),
        algorithm.c_str(),
        static_cast<gint32>(account.digits),
        static_cast<gint32>(account.period),
        static_cast<gint64>(created)));
    VariantPtr value(raw);

    gsize size = g_variant_get_size(value.get());
    std::string payload(size, '\0');
    g_variant_store(value.get(), payload.data());
    return payload;
}

std::optional<Account> decodeAccount(std::string_view bytes) {
    if (bytes.empty()) {
        return std::nullopt;
    }

    GBytes* raw_bytes = g_bytes_new(bytes.data(), bytes.size());
    GVariant* raw = g_variant_ref_sink(
        g_variant_new_from_bytes(G_VARIANT_TYPE(kPayloadType), raw_bytes, FALSE));
    g_bytes_unref(raw_bytes);
    VariantPtr value(raw);

    if (!g_variant_is_normal_form(value.get()) ||
        !g_variant_is_of_type(value.get(), G_VARIANT_TYPE(kPayloadType)) ||
        g_variant_n_children(value.get()) != 9) {
        return std::nullopt;
    }

    VariantPtr version_value(g_variant_ref_sink(g_variant_get_child_value(value.get(), 0)));
    const guint32 version = g_variant_get_uint32(version_value.get());
    if (version != kAccountPayloadVersion) {
        return std::nullopt;
    }

    VariantPtr id(g_variant_ref_sink(g_variant_get_child_value(value.get(), 1)));
    VariantPtr issuer(g_variant_ref_sink(g_variant_get_child_value(value.get(), 2)));
    VariantPtr name(g_variant_ref_sink(g_variant_get_child_value(value.get(), 3)));
    VariantPtr secret(g_variant_ref_sink(g_variant_get_child_value(value.get(), 4)));
    VariantPtr algorithm_value(g_variant_ref_sink(g_variant_get_child_value(value.get(), 5)));
    VariantPtr digits_value(g_variant_ref_sink(g_variant_get_child_value(value.get(), 6)));
    VariantPtr period_value(g_variant_ref_sink(g_variant_get_child_value(value.get(), 7)));
    VariantPtr created_value(g_variant_ref_sink(g_variant_get_child_value(value.get(), 8)));
    const gint32 digits = g_variant_get_int32(digits_value.get());
    const gint32 period = g_variant_get_int32(period_value.get());
    const gint64 created = g_variant_get_int64(created_value.get());

    Account account;
    account.id = stringFromVariant(id.get());
    account.issuer = stringFromVariant(issuer.get());
    account.name = stringFromVariant(name.get());
    account.secret = stringFromVariant(secret.get());
    const auto algorithm = algorithmFromKey(stringFromVariant(algorithm_value.get()));
    if (!algorithm.has_value()) {
        return std::nullopt;
    }
    account.algorithm = *algorithm;
    account.digits = digits;
    account.period = period;

    if (!g_uuid_string_is_valid(account.id.c_str()) || account.secret.empty() ||
        account.digits < 6 || account.digits > 8 || account.period < 1 ||
        account.period > 600) {
        return std::nullopt;
    }
    if (!g_utf8_validate(account.issuer.c_str(), -1, nullptr) ||
        !g_utf8_validate(account.name.c_str(), -1, nullptr) ||
        !g_utf8_validate(account.secret.c_str(), -1, nullptr)) {
        return std::nullopt;
    }
    try {
        if (decodeBase32(account.secret).empty()) {
            return std::nullopt;
        }
    } catch (const Base32Error&) {
        return std::nullopt;
    }

    account.createdAt = std::chrono::system_clock::time_point(std::chrono::seconds(created));
    return account;
}

}  // namespace only2fa
