// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "otpauth.hpp"

#include "base32.hpp"

#include <glib.h>

#include <algorithm>
#include <charconv>
#include <cctype>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace only2fa {
namespace {

[[noreturn]] void fail(const char* message) {
    throw OtpAuthError(message);
}

bool isSpace(char character) {
    switch (character) {
        case ' ':
        case '\t':
        case '\n':
        case '\r':
        case '\f':
        case '\v':
            return true;
        default:
            return false;
    }
}

std::string trim(std::string_view input) {
    std::size_t begin = 0;
    std::size_t end = input.size();
    while (begin < end && isSpace(input[begin])) {
        ++begin;
    }
    while (end > begin && isSpace(input[end - 1])) {
        --end;
    }
    return std::string(input.substr(begin, end - begin));
}

std::string trimSpaces(std::string_view input) {
    std::size_t begin = 0;
    std::size_t end = input.size();
    while (begin < end && input[begin] == ' ') {
        ++begin;
    }
    while (end > begin && input[end - 1] == ' ') {
        --end;
    }
    return std::string(input.substr(begin, end - begin));
}

std::string asciiLower(std::string_view input) {
    std::string result(input);
    for (char& character : result) {
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }
    return result;
}

std::string asciiUpper(std::string_view input) {
    std::string result(input);
    for (char& character : result) {
        character = static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
    }
    return result;
}

std::string normalizedSecret(std::string_view raw) {
    std::string cleaned;
    cleaned.reserve(raw.size());
    for (const char raw_character : raw) {
        if (isSpace(raw_character) || raw_character == '-' || raw_character == '=') {
            continue;
        }
        const auto character = static_cast<char>(std::toupper(static_cast<unsigned char>(raw_character)));
        const bool valid =
            (character >= 'A' && character <= 'Z') || (character >= '2' && character <= '7');
        if (!valid) {
            fail("That setup key isn't valid.");
        }
        cleaned.push_back(character);
    }

    if (cleaned.empty()) {
        fail("That setup key isn't valid.");
    }

    try {
        const auto decoded = decodeBase32(cleaned);
        if (decoded.empty()) {
            fail("That setup key isn't valid.");
        }
    } catch (const Base32Error&) {
        fail("That setup key isn't valid.");
    }
    return cleaned;
}

std::optional<int> parseInteger(std::string_view input) {
    if (input.empty()) {
        return std::nullopt;
    }
    std::size_t offset = 0;
    bool negative = false;
    if (input[0] == '+') {
        offset = 1;
    } else if (input[0] == '-') {
        negative = true;
        offset = 1;
    }
    if (offset >= input.size()) {
        return std::nullopt;
    }

    int value = 0;
    const char* first = input.data() + offset;
    const char* last = input.data() + input.size();
    const auto result = std::from_chars(first, last, value);
    if (result.ec != std::errc() || result.ptr != last) {
        return std::nullopt;
    }
    return negative ? -value : value;
}

OtpAuth parseUrl(std::string_view input) {
    GError* error = nullptr;
    GUri* parsed = g_uri_parse(std::string(input).c_str(), G_URI_FLAGS_ENCODED, &error);
    if (parsed == nullptr) {
        const bool had_error = error != nullptr;
        if (error != nullptr) {
            g_error_free(error);
        }
        if (had_error) {
            fail("That setup link couldn't be read.");
        }
        fail("That setup link couldn't be read.");
    }

    struct UriDeleter {
        void operator()(GUri* uri) const { g_uri_unref(uri); }
    };
    std::unique_ptr<GUri, UriDeleter> uri(parsed);

    const gchar* raw_scheme = g_uri_get_scheme(uri.get());
    if (raw_scheme == nullptr || asciiLower(raw_scheme) != "otpauth") {
        fail("That doesn't look like a setup key or setup link.");
    }

    const gchar* raw_host = g_uri_get_host(uri.get());
    const std::string host = raw_host != nullptr ? asciiLower(raw_host) : std::string();
    if (host != "totp") {
        const std::string type = host.empty() ? "UNKNOWN" : asciiUpper(host);
        const std::string message = "Only TOTP accounts are supported, not " + type + ".";
        throw OtpAuthError(message);
    }

    std::map<std::string, std::string> query;
    const gchar* raw_query = g_uri_get_query(uri.get());
    if (raw_query != nullptr && raw_query[0] != '\0') {
        GUriParamsIter iterator;
        g_uri_params_iter_init(
            &iterator, raw_query, -1, "&", G_URI_PARAMS_CASE_INSENSITIVE);
        gchar* attribute = nullptr;
        gchar* value = nullptr;
        GError* param_error = nullptr;
        while (g_uri_params_iter_next(&iterator, &attribute, &value, &param_error)) {
            const std::string key = asciiLower(attribute != nullptr ? attribute : "");
            const std::string item_value = value != nullptr ? value : "";
            if (query.find(key) == query.end()) {
                query.emplace(key, item_value);
            }
            g_free(attribute);
            g_free(value);
            attribute = nullptr;
            value = nullptr;
        }
        if (attribute != nullptr) {
            g_free(attribute);
        }
        if (value != nullptr) {
            g_free(value);
        }
        if (param_error != nullptr) {
            g_error_free(param_error);
            fail("That setup link couldn't be read.");
        }
    }

    auto secret_it = query.find("secret");
    if (secret_it == query.end() || secret_it->second.empty()) {
        fail("That setup link is missing its key.");
    }

    std::string issuer;
    if (auto issuer_it = query.find("issuer"); issuer_it != query.end()) {
        issuer = trim(issuer_it->second);
    }

    const gchar* raw_path = g_uri_get_path(uri.get());
    gchar* decoded_path = g_uri_unescape_string(raw_path != nullptr ? raw_path : "", nullptr);
    if (decoded_path == nullptr) {
        fail("That setup link couldn't be read.");
    }
    std::string path(decoded_path);
    g_free(decoded_path);

    if (!path.empty() && path.front() == '/') {
        path.erase(path.begin());
    }
    const std::string label = trim(path);

    std::string name = label;
    const auto colon = label.find(':');
    if (colon != std::string::npos) {
        const std::string prefix = trimSpaces(std::string_view(label).substr(0, colon));
        name = trimSpaces(std::string_view(label).substr(colon + 1));
        if (issuer.empty()) {
            issuer = prefix;
        }
    }

    std::string algorithm_name = "SHA1";
    if (auto algorithm_it = query.find("algorithm"); algorithm_it != query.end()) {
        algorithm_name = asciiUpper(algorithm_it->second);
        algorithm_name.erase(
            std::remove(algorithm_name.begin(), algorithm_name.end(), '-'), algorithm_name.end());
    }
    std::optional<Algorithm> algorithm;
    if (algorithm_name == "SHA1") {
        algorithm = Algorithm::Sha1;
    } else if (algorithm_name == "SHA256") {
        algorithm = Algorithm::Sha256;
    } else if (algorithm_name == "SHA512") {
        algorithm = Algorithm::Sha512;
    }
    if (!algorithm.has_value()) {
        fail("Only SHA-1, SHA-256, and SHA-512 are supported.");
    }

    int digits = 6;
    if (auto digits_it = query.find("digits"); digits_it != query.end()) {
        const auto value = parseInteger(digits_it->second);
        if (!value.has_value() || *value < 6 || *value > 8) {
            fail("Digits must be between 6 and 8.");
        }
        digits = *value;
    }

    int period = 30;
    if (auto period_it = query.find("period"); period_it != query.end()) {
        const auto value = parseInteger(period_it->second);
        if (!value.has_value() || *value < 1 || *value > 600) {
            fail("The period must be between 1 and 600 seconds.");
        }
        period = *value;
    }

    OtpAuth result;
    result.issuer = issuer;
    result.name = name;
    result.secret = normalizedSecret(secret_it->second);
    result.algorithm = *algorithm;
    result.digits = digits;
    result.period = period;
    return result;
}

}  // namespace

std::string OtpAuth::summary() const {
    return std::string(algorithmLabel(algorithm)) + " \u00b7 " + std::to_string(digits) +
           " digits \u00b7 " + std::to_string(period) + "s";
}

OtpAuth parseOtpAuth(std::string_view raw) {
    const std::string input = trim(raw);
    if (input.empty()) {
        fail("Paste a setup key.");
    }

    const std::string lowered = asciiLower(input);
    if (lowered.rfind("otpauth://", 0) == 0) {
        return parseUrl(input);
    }
    if (input.find("://") != std::string::npos) {
        fail("That doesn't look like a setup key or setup link.");
    }

    OtpAuth result;
    result.secret = normalizedSecret(input);
    return result;
}

}  // namespace only2fa
