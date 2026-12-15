// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "totp.hpp"

#include "base32.hpp"

#include <openssl/core_names.h>
#include <openssl/evp.h>
#include <openssl/params.h>

#include <array>
#include <cstdint>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>

namespace only2fa {
namespace {

struct MacDeleter {
    void operator()(EVP_MAC* mac) const { EVP_MAC_free(mac); }
};

struct MacContextDeleter {
    void operator()(EVP_MAC_CTX* context) const { EVP_MAC_CTX_free(context); }
};

std::string shaName(Algorithm algorithm) {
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

std::array<std::uint8_t, 8> bigEndianCounter(std::uint64_t counter) {
    std::array<std::uint8_t, 8> message{};
    for (int index = 7; index >= 0; --index) {
        message[static_cast<std::size_t>(index)] = static_cast<std::uint8_t>(counter & 0xffU);
        counter >>= 8U;
    }
    return message;
}

std::vector<std::uint8_t> hmac(
    Algorithm algorithm,
    const std::vector<std::uint8_t>& key,
    const std::array<std::uint8_t, 8>& message) {
    using MacPtr = std::unique_ptr<EVP_MAC, MacDeleter>;
    using ContextPtr = std::unique_ptr<EVP_MAC_CTX, MacContextDeleter>;

    MacPtr mac(EVP_MAC_fetch(nullptr, "HMAC", nullptr));
    if (!mac) {
        throw TotpError("Could not initialize HMAC.");
    }

    ContextPtr context(EVP_MAC_CTX_new(mac.get()));
    if (!context) {
        throw TotpError("Could not initialize HMAC.");
    }

    std::string digest = shaName(algorithm);
    OSSL_PARAM params[] = {
        OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, digest.data(), 0),
        OSSL_PARAM_construct_end(),
    };

    if (EVP_MAC_init(context.get(), key.data(), key.size(), params) != 1 ||
        EVP_MAC_update(context.get(), message.data(), message.size()) != 1) {
        throw TotpError("Could not calculate the authentication code.");
    }

    std::array<unsigned char, EVP_MAX_MD_SIZE> output{};
    std::size_t output_length = 0;
    if (EVP_MAC_final(context.get(), output.data(), &output_length, output.size()) != 1) {
        throw TotpError("Could not calculate the authentication code.");
    }

    return std::vector<std::uint8_t>(output.begin(),
                                     output.begin() + static_cast<std::ptrdiff_t>(output_length));
}

std::int64_t epochSeconds(TimePoint at) {
    const auto seconds = at.time_since_epoch().count();
    return seconds < 0 ? 0 : static_cast<std::int64_t>(seconds);
}

}  // namespace

std::string totpCode(
    std::string_view secret,
    Algorithm algorithm,
    int digits,
    int period,
    TimePoint at) {
    if (digits < 6 || digits > 8) {
        throw TotpError("TOTP digits must be between 6 and 8.");
    }
    if (period <= 0) {
        throw TotpError("TOTP period must be a positive number of seconds.");
    }

    std::vector<std::uint8_t> key;
    try {
        key = decodeBase32(secret);
    } catch (const Base32Error&) {
        throw TotpError("The setup key isn't valid.");
    }
    if (key.empty()) {
        throw TotpError("The secret is empty.");
    }

    struct KeyWiper {
        std::vector<std::uint8_t>& bytes;
        ~KeyWiper() {
            volatile std::uint8_t* data = bytes.data();
            for (std::size_t index = 0; index < bytes.size(); ++index) {
                data[index] = 0;
            }
        }
    } key_wiper{key};

    const auto seconds = epochSeconds(at);
    const auto counter = static_cast<std::uint64_t>(seconds / period);
    const auto message = bigEndianCounter(counter);
    const auto digest = hmac(algorithm, key, message);
    if (digest.size() < 20) {
        throw TotpError("Could not calculate the authentication code.");
    }

    // Dynamic truncation, RFC 4226 section 5.3.
    const auto offset = static_cast<std::size_t>(digest.back() & 0x0fU);
    if (offset + 4 > digest.size()) {
        throw TotpError("Could not calculate the authentication code.");
    }
    const std::uint32_t truncated =
        (static_cast<std::uint32_t>(digest[offset] & 0x7fU) << 24U) |
        (static_cast<std::uint32_t>(digest[offset + 1]) << 16U) |
        (static_cast<std::uint32_t>(digest[offset + 2]) << 8U) |
        static_cast<std::uint32_t>(digest[offset + 3]);

    std::uint64_t modulus = 1;
    for (int index = 0; index < digits; ++index) {
        modulus *= 10;
    }

    const auto value = static_cast<std::uint64_t>(truncated) % modulus;
    std::ostringstream stream;
    stream << std::setw(digits) << std::setfill('0') << value;
    return stream.str();
}

std::string totpCode(const Account& account, TimePoint at) {
    return totpCode(account.secret, account.algorithm, account.digits, account.period, at);
}

int secondsRemaining(int period, TimePoint at) {
    const int safe_period = period > 0 ? period : 1;
    const auto seconds = epochSeconds(at);
    const auto elapsed = static_cast<int>(seconds % safe_period);
    return elapsed == 0 ? safe_period : safe_period - elapsed;
}

}  // namespace only2fa
