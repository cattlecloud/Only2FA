// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Foundation
import Testing
@testable import Only2FACore

private enum TestError: Error {
    case unavailable
}

private final class FakeVaultBackend: VaultBackend {
    var items: [VaultItemKey: Data] = [:]
    var failList = false
    var failAddKinds: Set<VaultItemKind> = []
    var failDeleteKinds: Set<VaultItemKind> = []
    var operations: [(String, VaultItemKey)] = []

    func listItems() throws -> [RawVaultItem] {
        if failList { throw TestError.unavailable }
        return items.keys
            .sorted { lhs, rhs in
                if lhs.kind != rhs.kind { return lhs.kind.rawValue < rhs.kind.rawValue }
                return lhs.id.uuidString < rhs.id.uuidString
            }
            .map { RawVaultItem(key: $0, data: items[$0]!) }
    }

    func addItem(_ item: RawVaultItem) throws {
        if failAddKinds.contains(item.key.kind) { throw TestError.unavailable }
        operations.append(("add", item.key))
        items[item.key] = item.data
    }

    func deleteItem(_ key: VaultItemKey) throws {
        if failDeleteKinds.contains(key.kind) { throw TestError.unavailable }
        operations.append(("delete", key))
        items.removeValue(forKey: key)
    }

    func keys(of kind: VaultItemKind) -> [VaultItemKey] {
        items.keys.filter { $0.kind == kind }.sorted { $0.id.uuidString < $1.id.uuidString }
    }
}

private let baseDate = Date(timeIntervalSince1970: 1_800_000_000)
private let secret = "JBSWY3DPEHPK3PXP"

private func makeAccount(
    id: UUID = UUID(),
    createdAt: Date = baseDate,
    secret: String = secret
) -> Account {
    Account(
        id: id,
        issuer: "GitHub",
        name: "octocat",
        secret: secret,
        algorithm: .sha1,
        digits: 6,
        period: 30,
        createdAt: createdAt
    )
}

private func recordItem(_ record: VaultRecord) throws -> RawVaultItem {
    RawVaultItem(
        key: VaultItemKey(kind: .record, id: record.id),
        data: try VaultCoding.encode(record)
    )
}

private func secretItem(id: UUID, value: String = secret) throws -> RawVaultItem {
    RawVaultItem(
        key: VaultItemKey(kind: .secret, id: id),
        data: try VaultCoding.encode(VaultSecret(secret: value))
    )
}

private func project(
    _ items: [RawVaultItem],
    now: Date = baseDate.addingTimeInterval(3600)
) -> VaultProjection {
    VaultProjection(DecodedVault(items: items), now: now)
}

struct VaultProjectionTests {
    @Test func createAndSecretMakeVisibleAccount() throws {
        let account = makeAccount()
        let secretID = UUID()
        let create = VaultRecord.create(account: account, secretID: secretID)

        let state = project([try recordItem(create), try secretItem(id: secretID)])

        #expect(state.accounts.count == 1)
        #expect(state.accounts.first?.id == account.id)
        #expect(state.accounts.first?.secret == secret)
        #expect(state.secretsToClean.isEmpty)
        #expect(state.expiredAccounts.isEmpty)
    }

    @Test func createWithoutSecretIsNotAnAccount() throws {
        let account = makeAccount()
        let create = VaultRecord.create(account: account, secretID: UUID())

        let state = project([try recordItem(create)])

        #expect(state.accounts.isEmpty)
        #expect(state.secretsToClean.isEmpty)
        #expect(state.expiredAccounts.isEmpty)
    }

    @Test func tombstoneHidesAccountInAnyArrivalOrder() throws {
        let account = makeAccount()
        let secretID = UUID()
        let create = try recordItem(VaultRecord.create(account: account, secretID: secretID))
        let delete = try recordItem(VaultRecord.tombstone(
            account: account,
            secretID: secretID,
            at: baseDate.addingTimeInterval(60)
        ))
        let secret = try secretItem(id: secretID)

        let forwards = project([create, delete, secret])
        let backwards = project([secret, delete, create])

        #expect(forwards.accounts.isEmpty)
        #expect(backwards.accounts.isEmpty)
        #expect(forwards.secretsToClean == [secretID])
        #expect(forwards.secretsToClean == backwards.secretsToClean)
    }

    @Test func tombstoneForUnknownAccountSurvives() throws {
        let account = makeAccount()
        let secretID = UUID()
        let delete = try recordItem(VaultRecord.tombstone(
            account: account,
            secretID: secretID,
            at: baseDate
        ))

        let state = project([delete])

        #expect(state.accounts.isEmpty)
        #expect(state.secretsToClean == [secretID])
        #expect(state.expiredAccounts.isEmpty)
    }

    @Test func tombstoneOnlyAffectsItsAccount() throws {
        let first = makeAccount()
        let second = makeAccount(secret: "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ")
        let firstSecret = UUID()
        let secondSecret = UUID()
        let items = [
            try recordItem(VaultRecord.create(account: first, secretID: firstSecret)),
            try secretItem(id: firstSecret),
            try recordItem(VaultRecord.create(account: second, secretID: secondSecret)),
            try secretItem(id: secondSecret, value: second.secret),
            try recordItem(VaultRecord.tombstone(
                account: first,
                secretID: firstSecret,
                at: baseDate.addingTimeInterval(10)
            )),
        ]

        let state = project(items)

        #expect(state.accounts.map(\.id) == [second.id])
        #expect(state.secretsToClean == [firstSecret])
    }

    @Test func olderTombstoneIsNotRetiredAtExactlyThirtyDays() throws {
        let account = makeAccount()
        let secretID = UUID()
        let deleteAt = baseDate
        let create = VaultRecord.create(account: account, secretID: secretID)
        let delete = VaultRecord.tombstone(account: account, secretID: secretID, at: deleteAt)

        let state = project(
            [try recordItem(create), try recordItem(delete), try secretItem(id: secretID)],
            now: deleteAt.addingTimeInterval(VaultProjection.tombstoneLifetime)
        )

        #expect(state.expiredAccounts.isEmpty)
    }

    @Test func oldTombstoneRetiresWholeHistory() throws {
        let account = makeAccount()
        let secretID = UUID()
        let deleteAt = baseDate
        let create = VaultRecord.create(account: account, secretID: secretID)
        let firstDelete = VaultRecord.tombstone(account: account, secretID: secretID, at: deleteAt)
        let secondDelete = VaultRecord.tombstone(
            account: account,
            secretID: secretID,
            at: deleteAt.addingTimeInterval(100)
        )

        let state = project(
            [
                try recordItem(create),
                try recordItem(firstDelete),
                try recordItem(secondDelete),
                try secretItem(id: secretID),
            ],
            now: deleteAt.addingTimeInterval(VaultProjection.tombstoneLifetime + 1)
        )

        let history = try #require(state.expiredAccounts.first)
        #expect(history.accountID == account.id)
        #expect(Set(history.createRecordIDs) == [create.id])
        #expect(Set(history.tombstoneRecordIDs) == [firstDelete.id, secondDelete.id])
        #expect(history.secretIDs == [secretID])
    }

    @Test func unreadableAndNewerRecordsAreNeverScheduledForDeletion() throws {
        let newer = [UInt8]("{\"schemaVersion\":99,\"id\":\"\(UUID().uuidString)\"}".utf8)
        let garbage = Data("not json".utf8)
        let items = [
            RawVaultItem(key: VaultItemKey(kind: .record, id: UUID()), data: Data(newer)),
            RawVaultItem(key: VaultItemKey(kind: .secret, id: UUID()), data: garbage),
        ]

        let state = project(items)

        #expect(state.accounts.isEmpty)
        #expect(state.secretsToClean.isEmpty)
        #expect(state.expiredAccounts.isEmpty)
    }
}

@MainActor
struct AccountStoreTests {
    @Test func addStoresRecordAndSecretThenProjectsAccount() throws {
        let backend = FakeVaultBackend()
        let store = AccountStore(backend: backend, now: { baseDate })
        let account = makeAccount()

        try store.add(account)

        #expect(store.accounts.map(\.id) == [account.id])
        #expect(backend.keys(of: .record).count == 1)
        #expect(backend.keys(of: .secret).count == 1)
    }

    @Test func duplicateSecretIsRejected() throws {
        let backend = FakeVaultBackend()
        let store = AccountStore(backend: backend, now: { baseDate })
        try store.add(makeAccount())

        #expect(throws: AccountStoreError.duplicateAccount) {
            try store.add(makeAccount())
        }
        #expect(store.accounts.count == 1)
    }

    @Test func deleteWritesTombstoneAndRemovesSecretButKeepsLog() throws {
        let backend = FakeVaultBackend()
        let store = AccountStore(backend: backend, now: { baseDate })
        let account = makeAccount()
        try store.add(account)

        try store.delete(account)

        #expect(store.accounts.isEmpty)
        #expect(backend.keys(of: .record).count == 2)
        #expect(backend.keys(of: .secret).isEmpty)
    }

    @Test func failedTombstoneLeavesAccountAndSecretUntouched() throws {
        let backend = FakeVaultBackend()
        let store = AccountStore(backend: backend, now: { baseDate })
        let account = makeAccount()
        try store.add(account)
        backend.failAddKinds = [.record]

        #expect(throws: TestError.unavailable) {
            try store.delete(account)
        }

        #expect(store.accounts.map(\.id) == [account.id])
        #expect(backend.keys(of: .record).count == 1)
        #expect(backend.keys(of: .secret).count == 1)
    }

    @Test func failedSecretCleanupIsRetriedWithoutResurrectingAccount() throws {
        let backend = FakeVaultBackend()
        let store = AccountStore(backend: backend, now: { baseDate })
        let account = makeAccount()
        try store.add(account)
        backend.failDeleteKinds = [.secret]

        try store.delete(account)

        #expect(store.accounts.isEmpty)
        #expect(backend.keys(of: .secret).count == 1)

        backend.failDeleteKinds = []
        store.refresh()

        #expect(store.accounts.isEmpty)
        #expect(backend.keys(of: .secret).isEmpty)
        #expect(backend.keys(of: .record).count == 2)
    }

    @Test func expiredTombstoneDeletesCreateThenTombstone() throws {
        let backend = FakeVaultBackend()
        var now = baseDate
        let store = AccountStore(backend: backend, now: { now })
        let account = makeAccount()
        try store.add(account)
        try store.delete(account)
        let createKey = try #require(backend.keys(of: .record).first { key in
            guard let data = backend.items[key],
                  let record = try? VaultCoding.decode(VaultRecord.self, from: data) else { return false }
            return record.kind == .create
        })
        let tombstoneKey = try #require(backend.keys(of: .record).first { $0 != createKey })
        backend.operations.removeAll()

        now = baseDate.addingTimeInterval(VaultProjection.tombstoneLifetime + 1)
        store.refresh()

        #expect(backend.items.isEmpty)
        #expect(backend.operations.map(\.1) == [createKey, tombstoneKey])
        #expect(backend.operations.allSatisfy { $0.0 == "delete" })
    }

    @Test func tombstoneWaitsWhenCreateDeletionFails() throws {
        let backend = FakeVaultBackend()
        var now = baseDate
        let store = AccountStore(backend: backend, now: { now })
        let account = makeAccount()
        try store.add(account)
        try store.delete(account)
        let recordKeys = backend.keys(of: .record)
        #expect(recordKeys.count == 2)
        backend.failDeleteKinds = [.record]

        now = baseDate.addingTimeInterval(VaultProjection.tombstoneLifetime + 1)
        store.refresh()

        #expect(backend.keys(of: .record).count == 2)
        #expect(store.accounts.isEmpty)

        backend.failDeleteKinds = []
        store.refresh()

        #expect(backend.items.isEmpty)
    }

    @Test func tombstoneWaitsWhenSecretDeletionFails() throws {
        let backend = FakeVaultBackend()
        var now = baseDate
        let store = AccountStore(backend: backend, now: { now })
        let account = makeAccount()
        try store.add(account)
        backend.failDeleteKinds = [.secret]
        try store.delete(account)

        now = baseDate.addingTimeInterval(VaultProjection.tombstoneLifetime + 1)
        store.refresh()

        // The create is gone, but the tombstone and secret remain because the
        // secret delete failed.
        #expect(backend.keys(of: .secret).count == 1)
        #expect(backend.keys(of: .record).count == 1)
        #expect(store.accounts.isEmpty)

        backend.failDeleteKinds = []
        store.refresh()

        #expect(backend.items.isEmpty)
    }

    @Test func readFailureKeepsExistingAccounts() throws {
        let backend = FakeVaultBackend()
        let store = AccountStore(backend: backend, now: { baseDate })
        let account = makeAccount()
        try store.add(account)

        backend.failList = true
        store.refresh()

        #expect(store.accounts.map(\.id) == [account.id])
        backend.failList = false
        store.refresh()
        #expect(store.accounts.map(\.id) == [account.id])
    }

    @Test func secretWriteFailureSuppressesIncompleteAccount() throws {
        let backend = FakeVaultBackend()
        let store = AccountStore(backend: backend, now: { baseDate })
        backend.failAddKinds = [.secret]

        #expect(throws: TestError.unavailable) {
            try store.add(makeAccount())
        }

        #expect(store.accounts.isEmpty)
        #expect(backend.keys(of: .record).count == 2)
        #expect(backend.keys(of: .secret).isEmpty)
        backend.failAddKinds = []
        store.refresh()
        #expect(store.accounts.isEmpty)
    }

    @Test func anotherDevicesTombstoneRemovesAccountOnRefresh() throws {
        let backend = FakeVaultBackend()
        let store = AccountStore(backend: backend, now: { baseDate })
        let account = makeAccount()
        let secretID = UUID()
        backend.items[VaultItemKey(kind: .record, id: UUID())] = try VaultCoding.encode(
            VaultRecord.create(account: account, secretID: secretID)
        )
        backend.items[VaultItemKey(kind: .secret, id: secretID)] = try VaultCoding.encode(
            VaultSecret(secret: secret)
        )
        store.refresh()
        #expect(store.accounts.count == 1)

        // Simulate the tombstone arriving from iCloud Keychain.
        backend.items[VaultItemKey(kind: .record, id: UUID())] = try VaultCoding.encode(
            VaultRecord.tombstone(account: account, secretID: secretID, at: baseDate)
        )
        store.refresh()

        #expect(store.accounts.isEmpty)
        #expect(backend.keys(of: .secret).isEmpty)
    }
}
