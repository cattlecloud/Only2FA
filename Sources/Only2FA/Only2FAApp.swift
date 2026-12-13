// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: AGPL-3.0

import AppKit
import Only2FACore
import SwiftUI

@main
struct Only2FAApp: App {
    @NSApplicationDelegateAdaptor(AppDelegate.self) private var delegate

    private let store = AccountStore.shared
    private let model = AppModel()

    var body: some Scene {
        WindowGroup("Only2FA") {
            ContentView(store: store, model: model)
                .preferredColorScheme(.dark)
        }
        .defaultSize(width: 480, height: 560)
        .windowResizability(.contentMinSize)
        .commands {
            CommandGroup(replacing: .newItem) {
                Button("Add Account…") { model.beginAdd() }
                    .keyboardShortcut("n", modifiers: .command)
            }
        }
    }
}

final class AppDelegate: NSObject, NSApplicationDelegate {
    // Launched from a terminal (no .app bundle), the process does not
    // automatically become the frontmost app. This brings it forward and
    // pins the dark appearance that the palette assumes.
    func applicationDidFinishLaunching(_ notification: Notification) {
        NSApp.setActivationPolicy(.regular)
        NSApp.appearance = NSAppearance(named: .darkAqua)
        NSApp.activate()
    }

    // Quit when the window is closed so `just run` returns to the shell.
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool {
        true
    }
}
