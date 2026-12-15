// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "account.hpp"

#include <glib.h>

#include <cctype>

namespace only2fa {

std::string_view algorithmKey(Algorithm algorithm) {
    switch (algorithm) {
        case Algorithm::Sha1:
            return "SHA1";
        case Algorithm::Sha256:
            return "SHA256";
        case Algorithm::Sha512:
            return "SHA512";
    }
    return "SHA1";
}

std::string_view algorithmLabel(Algorithm algorithm) {
    switch (algorithm) {
        case Algorithm::Sha1:
            return "SHA-1";
        case Algorithm::Sha256:
            return "SHA-256";
        case Algorithm::Sha512:
            return "SHA-512";
    }
    return "SHA-1";
}

std::optional<Algorithm> algorithmFromKey(std::string_view key) {
    if (key == "SHA1") {
        return Algorithm::Sha1;
    }
    if (key == "SHA256") {
        return Algorithm::Sha256;
    }
    if (key == "SHA512") {
        return Algorithm::Sha512;
    }
    return std::nullopt;
}

std::string Account::title() const {
    return issuer.empty() ? name : issuer;
}

std::string Account::subtitle() const {
    return issuer.empty() ? std::string() : name;
}

std::string newAccountId() {
    gchar* value = g_uuid_string_random();
    std::string id(value);
    g_free(value);
    return id;
}

std::string formatCode(std::string_view code) {
    if (code.size() < 6) {
        return std::string(code);
    }
    const auto middle = code.size() / 2;
    std::string formatted;
    formatted.reserve(code.size() + 1);
    formatted.append(code.substr(0, middle));
    formatted.push_back(' ');
    formatted.append(code.substr(middle));
    return formatted;
}

}  // namespace only2fa
