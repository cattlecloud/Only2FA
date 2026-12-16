// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "add_account_dialog.hpp"
#include "core/account_store.hpp"

#include <adwaita.h>

#include <memory>
#include <string>
#include <vector>

namespace only2fa {

class AccountRow;

class MainWindow {
public:
    MainWindow(GtkApplication* application, AccountStore& store);
    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;
    ~MainWindow();

    GtkWindow* window() const { return window_; }
    void start();
    void present();
    void beginAdd();

    void showAbout();
    void showLicense();
    void openWebsite();

private:
    struct PendingRequest {
        MainWindow* self = nullptr;
        std::string account_id;
    };

    static void onAddClicked(GtkButton* button, gpointer user_data);
    static void onAddAccountAction(GSimpleAction* action, GVariant* parameter, gpointer user_data);
    static void onRetryClicked(GtkButton* button, gpointer user_data);
    static void onWebsiteClicked(GtkButton* button, gpointer user_data);
    static void onAboutWebsiteClicked(GtkButton* button, gpointer user_data);
    static void onAboutLicenseClicked(GtkButton* button, gpointer user_data);
    static void onDeleteResponse(GObject* source, GAsyncResult* result, gpointer user_data);
    static void onAlertDismissed(GObject* source, GAsyncResult* result, gpointer user_data);
    static void onUriLaunched(GObject* source, GAsyncResult* result, gpointer user_data);
    static gboolean onTick(gpointer user_data);
    static gboolean onCopyTimeout(gpointer user_data);

    GtkWidget* buildHeader();
    GtkWidget* buildFooter();
    GtkWidget* buildLoadingPage();
    GtkWidget* buildEmptyPage();
    GtkWidget* buildErrorPage();
    GtkWidget* buildListPage();

    void onStoreChanged();
    void openUri(const char* uri);
    void rebuildRows();
    void updateHeader();
    void updateCopiedStates();
    void copyAccount(const std::string& account_id);
    void requestDelete(const std::string& account_id);
    void removeAccount(const std::string& account_id);
    void showError(const std::string& heading, const std::string& body);
    const Account* findAccount(const std::string& account_id) const;

    GtkApplication* application_ = nullptr;
    GtkWindow* window_ = nullptr;
    AccountStore& store_;
    std::unique_ptr<AddAccountDialog> add_dialog_;

    GtkWidget* stack_ = nullptr;
    GtkWidget* list_box_ = nullptr;
    GtkWidget* count_label_ = nullptr;
    GtkWidget* error_label_ = nullptr;
    GtkWidget* retry_button_ = nullptr;

    std::vector<std::unique_ptr<AccountRow>> rows_;
    std::string copied_id_;
    guint tick_source_ = 0;
    guint copy_timeout_source_ = 0;
    bool started_ = false;
};

}  // namespace only2fa
