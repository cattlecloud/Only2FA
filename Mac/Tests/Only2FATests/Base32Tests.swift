// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Foundation
import Only2FACore
import Testing

struct Base32Tests {
    // RFC 4648 section 10 example: "Hello!\xDE\xAD\xBE\xEF"
    private let expected = Data([0x48, 0x65, 0x6c, 0x6c, 0x6f, 0x21, 0xde, 0xad, 0xbe, 0xef])

    @Test func decodesRFC4648Example() throws {
        #expect(try Base32.decode("JBSWY3DPEHPK3PXP") == expected)
    }

    @Test func ignoresCaseSpacesHyphensAndPadding() throws {
        #expect(try Base32.decode("jbsw y3dp-ehpk 3pxp====") == expected)
    }

    @Test func rejectsInvalidCharacters() {
        #expect(throws: Base32Error.invalidCharacter("1")) {
            try Base32.decode("JBSW1")
        }
    }

    @Test func rejectsCharactersAfterPadding() {
        #expect(throws: Base32Error.invalidCharacter("A")) {
            try Base32.decode("JBSW===A")
        }
    }
}
