// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/account_store.hpp"
#include "storage/secret_service_backend.hpp"
#include "ui/main_window.hpp"

#include <adwaita.h>

#include <memory>

namespace only2fa {

/// Owns the backend, account store, and main window for the GtkApplication.
class Application {
public:
    explicit Application(AdwApplication* application);
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    ~Application();

private:
    static void onStartup(GtkApplication* application, gpointer user_data);
    static void onActivate(GtkApplication* application, gpointer user_data);

    static void onAbout(GSimpleAction* action, GVariant* parameter, gpointer user_data);
    static void onLicense(GSimpleAction* action, GVariant* parameter, gpointer user_data);
    static void onWebsite(GSimpleAction* action, GVariant* parameter, gpointer user_data);
    static void onQuit(GSimpleAction* action, GVariant* parameter, gpointer user_data);

    void installActions();

    AdwApplication* application_ = nullptr;
    SecretServiceBackend backend_;
    AccountStore store_{backend_};
    std::unique_ptr<MainWindow> window_;
};

}  // namespace only2fa
