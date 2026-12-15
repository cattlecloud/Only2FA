// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "base32.hpp"

#include <string>

namespace only2fa {

std::vector<std::uint8_t> decodeBase32(std::string_view input) {
    std::uint32_t accumulator = 0;
    int bit_count = 0;
    bool saw_padding = false;
    std::vector<std::uint8_t> output;

    for (const char raw : input) {
        if (raw == ' ' || raw == '-') {
            continue;
        }
        if (raw == '=') {
            saw_padding = true;
            continue;
        }

        char character = raw;
        if (character >= 'a' && character <= 'z') {
            character = static_cast<char>(character - 'a' + 'A');
        }

        std::uint32_t value = 0;
        if (character >= 'A' && character <= 'Z') {
            value = static_cast<std::uint32_t>(character - 'A');
        } else if (character >= '2' && character <= '7') {
            value = static_cast<std::uint32_t>(character - '2' + 26);
        } else {
            std::string message = "Invalid Base32 character: ";
            message.push_back(raw);
            throw Base32Error(message);
        }

        if (saw_padding) {
            std::string message = "Invalid Base32 character after padding: ";
            message.push_back(raw);
            throw Base32Error(message);
        }

        accumulator = (accumulator << 5U) | value;
        bit_count += 5;
        if (bit_count >= 8) {
            bit_count -= 8;
            output.push_back(static_cast<std::uint8_t>((accumulator >> bit_count) & 0xffU));
        }
    }

    return output;
}

}  // namespace only2fa
