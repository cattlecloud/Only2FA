// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Foundation

public enum Base32Error: Error, Equatable, Sendable {
    case invalidCharacter(Character)
}

/// Minimal RFC 4648 Base32 decoder. TOTP secrets are not available in any
/// system framework, so this is the one bit of encoding we implement.
public enum Base32 {
    private static let alphabet: [Character: UInt8] = {
        var table: [Character: UInt8] = [:]
        for (index, character) in "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567".enumerated() {
            table[character] = UInt8(index)
        }
        return table
    }()

    /// Decodes Base32 case-insensitively, ignoring spaces, hyphens, and
    /// padding. Trailing bits are discarded, as RFC 4648 permits.
    public static func decode(_ input: String) throws -> Data {
        var accumulator: UInt32 = 0
        var bitCount = 0
        var output = Data()
        var sawPadding = false

        for character in input.uppercased() {
            switch character {
            case " ", "-":
                continue
            case "=":
                sawPadding = true
                continue
            default:
                break
            }

            guard !sawPadding else { throw Base32Error.invalidCharacter(character) }
            guard let value = alphabet[character] else { throw Base32Error.invalidCharacter(character) }

            accumulator = (accumulator << 5) | UInt32(value)
            bitCount += 5

            if bitCount >= 8 {
                bitCount -= 8
                output.append(UInt8((accumulator >> UInt32(bitCount)) & 0xff))
            }
        }

        return output
    }
}
