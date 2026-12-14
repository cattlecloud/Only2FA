// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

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
                .onAppear {
                    store.startRefreshing()
                    store.refresh()
                }
                .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in
                    store.refresh()
                }
                .onReceive(NSWorkspace.shared.notificationCenter.publisher(for: NSWorkspace.didWakeNotification)) { _ in
                    store.refresh()
                }
                .preferredColorScheme(.dark)
                .background(WindowConfigurator().frame(width: 0, height: 0))
                .containerBackground(for: .window) {
                    WindowGlassBackground()
                }
        }
        .defaultSize(width: 480, height: 560)
        .windowResizability(.contentMinSize)
        .commands {
            CommandGroup(replacing: .newItem) {
                Button("Add Account…") { model.beginAdd() }
                    .keyboardShortcut("n", modifiers: .command)
            }
            CommandGroup(replacing: .appInfo) {
                Button("About Only2FA") {
                    NSApp.orderFrontStandardAboutPanel(options: [
                        .applicationName: "Only2FA",
                        .credits: AppDelegate.aboutCredits
                    ])
                }
            }
            CommandGroup(replacing: .help) {
                Button("Only2FA License") { AppDelegate.openLicense() }
                Link("Only2FA Website", destination: URL(string: "https://onlylogins.net/only2fa/")!)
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

    // Multi-line credits for the standard About panel, with the project and
    // support URLs rendered as clickable links.
    static var aboutCredits: NSAttributedString {
        let text = "A native macOS two-factor authenticator.\n"
            + "\n"
            + "BSD-3-Clause licensed.\n"
            + "\n"
            + "onlylogins.net/only2fa"

        let credits = NSMutableAttributedString(
            string: text,
            attributes: [
                .font: NSFont.systemFont(ofSize: 11),
                .foregroundColor: NSColor.secondaryLabelColor
            ]
        )

        if let label = text.range(of: "onlylogins.net/only2fa"),
           let url = URL(string: "https://onlylogins.net/only2fa") {
            credits.addAttributes(
                [.link: url, .foregroundColor: NSColor.linkColor],
                range: NSRange(label, in: text)
            )
        }

        return credits
    }

    // BSD-3-Clause requires the notice to accompany binary distributions.
    // Show the bundled copy when running from the .app; fall back to the
    // repository when running unbundled via `swift run`.
    static func openLicense() {
        if let bundled = Bundle.main.url(forResource: "LICENSE", withExtension: nil) {
            NSWorkspace.shared.open(bundled)
        } else if let source = URL(string: "https://github.com/cattlecloud/Only2FA/blob/main/LICENSE") {
            NSWorkspace.shared.open(source)
        }
    }
}
