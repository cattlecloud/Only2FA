// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Foundation
import Only2FACore
import Testing

struct AccountTests {
    @Test func secretIsNeverSerialized() throws {
        let account = Account(issuer: "GitHub", name: "octocat", secret: "JBSWY3DPEHPK3PXP")

        let data = try JSONEncoder().encode(account)
        let json = String(decoding: data, as: UTF8.self)

        #expect(!json.contains("JBSWY3DPEHPK3PXP"))
        #expect(!json.lowercased().contains("secret"))

        let decoded = try JSONDecoder().decode(Account.self, from: data)
        #expect(decoded.secret.isEmpty)
        #expect(decoded.issuer == "GitHub")
        #expect(decoded.name == "octocat")
        #expect(decoded.algorithm == .sha1)
        #expect(decoded.digits == 6)
        #expect(decoded.period == 30)
    }

    @Test func titleFallsBackToName() {
        let bare = Account(issuer: "", name: "octocat", secret: "JBSWY3DPEHPK3PXP")
        #expect(bare.title == "octocat")
        #expect(bare.subtitle.isEmpty)

        let full = Account(issuer: "GitHub", name: "octocat", secret: "JBSWY3DPEHPK3PXP")
        #expect(full.title == "GitHub")
        #expect(full.subtitle == "octocat")
    }
}
