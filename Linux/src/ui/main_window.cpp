// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "main_window.hpp"

#include "account_row.hpp"
#include "core/totp.hpp"

#include <algorithm>
#include <chrono>
#include <optional>
#include <utility>

#ifndef ONLY2FA_VERSION
#define ONLY2FA_VERSION "0.0.0"
#endif

namespace only2fa {
namespace {

constexpr const char* kOnly2faWebsite = "https://onlylogins.net/only2fa";
constexpr const char* kOnlyLoginsWebsite = "https://onlylogins.net";

void setAccessibleLabel(GtkWidget* widget, const char* label) {
    gtk_accessible_update_property(
        GTK_ACCESSIBLE(widget), GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
}

GtkWidget* makeSymbolicIcon(const char* name, int size) {
    GtkWidget* image = gtk_image_new_from_icon_name(name);
    gtk_image_set_pixel_size(GTK_IMAGE(image), size);
    return image;
}

}  // namespace

MainWindow::MainWindow(GtkApplication* application, AccountStore& store)
    : application_(application), store_(store) {
    window_ = GTK_WINDOW(adw_application_window_new(application_));
    gtk_window_set_title(window_, "Only2FA");
    gtk_window_set_default_size(window_, 480, 560);
    gtk_widget_set_size_request(GTK_WIDGET(window_), 420, 360);
    gtk_window_set_icon_name(window_, "net.cattlecloud.only2fa");
    gtk_widget_add_css_class(GTK_WIDGET(window_), "only2fa-surface");

    GtkWidget* toolbar = adw_toolbar_view_new();
    gtk_widget_add_css_class(toolbar, "only2fa-toolbar");
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(toolbar), buildHeader());

    stack_ = gtk_stack_new();
    gtk_widget_add_css_class(stack_, "content-stack");
    gtk_widget_set_hexpand(stack_, TRUE);
    gtk_widget_set_vexpand(stack_, TRUE);
    gtk_stack_add_named(GTK_STACK(stack_), buildLoadingPage(), "loading");
    gtk_stack_add_named(GTK_STACK(stack_), buildEmptyPage(), "empty");
    gtk_stack_add_named(GTK_STACK(stack_), buildErrorPage(), "error");
    gtk_stack_add_named(GTK_STACK(stack_), buildListPage(), "list");
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(toolbar), stack_);
    adw_toolbar_view_add_bottom_bar(ADW_TOOLBAR_VIEW(toolbar), buildFooter());
    adw_application_window_set_content(
        ADW_APPLICATION_WINDOW(window_), toolbar);

    GSimpleAction* add_action = g_simple_action_new("add-account", nullptr);
    g_signal_connect(
        add_action, "activate", G_CALLBACK(&MainWindow::onAddAccountAction), this);
    g_action_map_add_action(G_ACTION_MAP(window_), G_ACTION(add_action));
    g_object_unref(add_action);

    add_dialog_ = std::make_unique<AddAccountDialog>(window_, store_, [] {});
    store_.setOnChanged([this] { onStoreChanged(); });
    onStoreChanged();

    tick_source_ = g_timeout_add(250, &MainWindow::onTick, this);
}

MainWindow::~MainWindow() {
    if (tick_source_ != 0) {
        g_source_remove(tick_source_);
        tick_source_ = 0;
    }
    if (copy_timeout_source_ != 0) {
        g_source_remove(copy_timeout_source_);
        copy_timeout_source_ = 0;
    }
    store_.setOnChanged({});
}

void MainWindow::start() {
    if (started_) {
        return;
    }
    started_ = true;
    store_.load();
}

void MainWindow::present() {
    gtk_window_present(window_);
}

void MainWindow::beginAdd() {
    if (!add_dialog_->isOpen()) {
        gtk_window_present(window_);
        add_dialog_->present();
    }
}

GtkWidget* MainWindow::buildHeader() {
    GtkWidget* header = gtk_header_bar_new();
    gtk_widget_add_css_class(header, "main-header");
    gtk_header_bar_set_show_title_buttons(GTK_HEADER_BAR(header), TRUE);
    gtk_header_bar_set_decoration_layout(GTK_HEADER_BAR(header), ":minimize,maximize,close");
    GtkWidget* empty_title = gtk_label_new("");
    gtk_widget_set_visible(empty_title, FALSE);
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(header), empty_title);

    GtkWidget* accounts = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_valign(accounts, GTK_ALIGN_CENTER);
    GtkWidget* title = gtk_label_new("Accounts");
    gtk_widget_add_css_class(title, "header-title");
    gtk_box_append(GTK_BOX(accounts), title);

    count_label_ = gtk_label_new("0");
    gtk_widget_add_css_class(count_label_, "count-badge");
    gtk_widget_set_valign(count_label_, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(accounts), count_label_);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(header), accounts);

    GtkWidget* add_button = gtk_button_new();
    gtk_widget_add_css_class(add_button, "primary-circle");
    gtk_widget_set_valign(add_button, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(add_button, "Add Account (Ctrl+N)");
    gtk_button_set_child(GTK_BUTTON(add_button), makeSymbolicIcon("only2fa-plus-symbolic", 13));
    setAccessibleLabel(add_button, "Add Account");
    g_signal_connect(add_button, "clicked", G_CALLBACK(&MainWindow::onAddClicked), this);

    GtkWidget* menu_button = gtk_menu_button_new();
    gtk_widget_add_css_class(menu_button, "menu-button");
    gtk_widget_set_valign(menu_button, GTK_ALIGN_CENTER);
    gtk_menu_button_set_primary(GTK_MENU_BUTTON(menu_button), TRUE);
    gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(menu_button), "only2fa-menu-symbolic");
    setAccessibleLabel(menu_button, "Main Menu");

    GMenu* menu = g_menu_new();
    GMenu* about_section = g_menu_new();
    g_menu_append(about_section, "About Only2FA", "app.about");
    GMenu* links_section = g_menu_new();
    g_menu_append(links_section, "Only2FA License", "app.license");
    g_menu_append(links_section, "Only2FA Website", "app.website");
    GMenu* quit_section = g_menu_new();
    g_menu_append(quit_section, "Quit", "app.quit");
    g_menu_append_section(menu, nullptr, G_MENU_MODEL(about_section));
    g_menu_append_section(menu, nullptr, G_MENU_MODEL(links_section));
    g_menu_append_section(menu, nullptr, G_MENU_MODEL(quit_section));
    g_object_unref(about_section);
    g_object_unref(links_section);
    g_object_unref(quit_section);
    gtk_menu_button_set_menu_model(GTK_MENU_BUTTON(menu_button), G_MENU_MODEL(menu));
    g_object_unref(menu);
    // GtkHeaderBar packs end children in reverse insertion order, so the menu
    // goes in first to leave the add button closest to the account list.
    gtk_header_bar_pack_end(GTK_HEADER_BAR(header), menu_button);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(header), add_button);

    return header;
}

GtkWidget* MainWindow::buildFooter() {
    GtkWidget* footer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_add_css_class(footer, "main-footer");
    gtk_widget_set_size_request(footer, -1, 34);
    gtk_widget_set_margin_start(footer, 16);
    gtk_widget_set_margin_end(footer, 16);

    GtkWidget* lock = makeSymbolicIcon("only2fa-lock-symbolic", 11);
    gtk_widget_add_css_class(lock, "footer-lock");
    gtk_widget_set_valign(lock, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(footer), lock);

    GtkWidget* link = gtk_button_new_with_label("onlylogins.net");
    gtk_widget_add_css_class(link, "footer-link");
    gtk_widget_set_valign(link, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(link, "Open onlylogins.net");
    gtk_widget_set_focus_on_click(link, FALSE);
    g_signal_connect(link, "clicked", G_CALLBACK(&MainWindow::onWebsiteClicked), this);
    gtk_box_append(GTK_BOX(footer), link);
    return footer;
}

GtkWidget* MainWindow::buildLoadingPage() {
    GtkWidget* page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_halign(page, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(page, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(page, TRUE);
    gtk_widget_set_vexpand(page, TRUE);

    GtkWidget* spinner = gtk_spinner_new();
    gtk_widget_set_size_request(spinner, 24, 24);
    gtk_widget_set_halign(spinner, GTK_ALIGN_CENTER);
    gtk_spinner_start(GTK_SPINNER(spinner));
    gtk_box_append(GTK_BOX(page), spinner);

    GtkWidget* label = gtk_label_new("Reading your keyring…");
    gtk_widget_add_css_class(label, "state-message");
    gtk_box_append(GTK_BOX(page), label);
    return page;
}

GtkWidget* MainWindow::buildEmptyPage() {
    GtkWidget* page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_halign(page, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(page, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(page, TRUE);
    gtk_widget_set_vexpand(page, TRUE);
    gtk_widget_set_margin_start(page, 24);
    gtk_widget_set_margin_end(page, 24);
    gtk_widget_set_margin_top(page, 24);
    gtk_widget_set_margin_bottom(page, 24);

    GtkWidget* icon_circle = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(icon_circle, "empty-icon-circle");
    gtk_widget_set_size_request(icon_circle, 56, 56);
    gtk_widget_set_halign(icon_circle, GTK_ALIGN_CENTER);
    gtk_widget_set_vexpand(icon_circle, FALSE);
    GtkWidget* key = makeSymbolicIcon("only2fa-key-symbolic", 26);
    gtk_widget_add_css_class(key, "empty-icon");
    gtk_widget_set_halign(key, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(key, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(key, TRUE);
    gtk_widget_set_vexpand(key, TRUE);
    gtk_box_append(GTK_BOX(icon_circle), key);
    gtk_widget_set_margin_bottom(icon_circle, 4);
    gtk_box_append(GTK_BOX(page), icon_circle);

    GtkWidget* title = gtk_label_new("No accounts yet");
    gtk_widget_add_css_class(title, "empty-title");
    gtk_box_append(GTK_BOX(page), title);

    GtkWidget* hint =
        gtk_label_new("Press Ctrl+N, then paste a setup key or setup link.");
    gtk_widget_add_css_class(hint, "empty-hint");
    gtk_label_set_wrap(GTK_LABEL(hint), TRUE);
    gtk_label_set_justify(GTK_LABEL(hint), GTK_JUSTIFY_CENTER);
    gtk_label_set_max_width_chars(GTK_LABEL(hint), 48);
    gtk_box_append(GTK_BOX(page), hint);

    GtkWidget* hint2 = gtk_label_new("Accounts are stored in your system keyring.");
    gtk_widget_add_css_class(hint2, "empty-hint");
    gtk_widget_add_css_class(hint2, "secondary");
    gtk_label_set_wrap(GTK_LABEL(hint2), TRUE);
    gtk_label_set_justify(GTK_LABEL(hint2), GTK_JUSTIFY_CENTER);
    gtk_label_set_max_width_chars(GTK_LABEL(hint2), 48);
    gtk_box_append(GTK_BOX(page), hint2);

    GtkWidget* add_button = gtk_button_new_with_label("Add Account");
    gtk_widget_add_css_class(add_button, "brass-button");
    gtk_widget_set_halign(add_button, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(add_button, 8);
    g_signal_connect(add_button, "clicked", G_CALLBACK(&MainWindow::onAddClicked), this);
    gtk_box_append(GTK_BOX(page), add_button);
    return page;
}

GtkWidget* MainWindow::buildErrorPage() {
    GtkWidget* page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_halign(page, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(page, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(page, TRUE);
    gtk_widget_set_vexpand(page, TRUE);
    gtk_widget_set_margin_start(page, 24);
    gtk_widget_set_margin_end(page, 24);
    gtk_widget_set_margin_top(page, 24);
    gtk_widget_set_margin_bottom(page, 24);

    GtkWidget* title = gtk_label_new("Couldn't open the keyring");
    gtk_widget_add_css_class(title, "empty-title");
    gtk_box_append(GTK_BOX(page), title);

    error_label_ = gtk_label_new("");
    gtk_widget_add_css_class(error_label_, "empty-hint");
    gtk_label_set_wrap(GTK_LABEL(error_label_), TRUE);
    gtk_label_set_justify(GTK_LABEL(error_label_), GTK_JUSTIFY_CENTER);
    gtk_label_set_max_width_chars(GTK_LABEL(error_label_), 46);
    gtk_box_append(GTK_BOX(page), error_label_);

    retry_button_ = gtk_button_new_with_label("Try Again");
    gtk_widget_add_css_class(retry_button_, "brass-button");
    gtk_widget_set_halign(retry_button_, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(retry_button_, 8);
    g_signal_connect(retry_button_, "clicked", G_CALLBACK(&MainWindow::onRetryClicked), this);
    gtk_box_append(GTK_BOX(page), retry_button_);
    return page;
}

GtkWidget* MainWindow::buildListPage() {
    GtkWidget* scrolled = gtk_scrolled_window_new();
    gtk_widget_add_css_class(scrolled, "account-scroll");
    gtk_widget_set_hexpand(scrolled, TRUE);
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_scrolled_window_set_policy(
        GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    list_box_ = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(list_box_, "account-list");
    gtk_widget_set_margin_start(list_box_, 12);
    gtk_widget_set_margin_end(list_box_, 12);
    gtk_widget_set_margin_top(list_box_, 12);
    gtk_widget_set_margin_bottom(list_box_, 12);
    gtk_widget_set_hexpand(list_box_, TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list_box_);
    return scrolled;
}

void MainWindow::onStoreChanged() {
    updateHeader();

    switch (store_.state()) {
        case AccountStore::State::Idle:
        case AccountStore::State::Loading:
            gtk_stack_set_visible_child_name(GTK_STACK(stack_), "loading");
            break;
        case AccountStore::State::Failed:
            gtk_label_set_text(GTK_LABEL(error_label_), store_.errorMessage().c_str());
            gtk_stack_set_visible_child_name(GTK_STACK(stack_), "error");
            break;
        case AccountStore::State::Loaded:
            rebuildRows();
            gtk_stack_set_visible_child_name(
                GTK_STACK(stack_), store_.accounts().empty() ? "empty" : "list");
            break;
    }
}

void MainWindow::updateHeader() {
    const std::size_t count = store_.accounts().size();
    const std::string text = std::to_string(count);
    gtk_label_set_text(GTK_LABEL(count_label_), text.c_str());
    const std::string accessible =
        count == 1 ? "1 account" : text + " accounts";
    gtk_accessible_update_property(
        GTK_ACCESSIBLE(count_label_),
        GTK_ACCESSIBLE_PROPERTY_LABEL,
        accessible.c_str(),
        -1);
}

void MainWindow::rebuildRows() {
    while (GtkWidget* child = gtk_widget_get_first_child(list_box_)) {
        gtk_box_remove(GTK_BOX(list_box_), child);
    }
    rows_.clear();

    for (const auto& account : store_.accounts()) {
        AccountRow::Callbacks callbacks;
        const std::string id = account.id;
        callbacks.on_copy = [this, id] { copyAccount(id); };
        callbacks.on_delete = [this, id] { requestDelete(id); };
        auto row = std::make_unique<AccountRow>(account, std::move(callbacks));
        gtk_box_append(GTK_BOX(list_box_), row->widget());
        rows_.push_back(std::move(row));
    }
    updateCopiedStates();
}

void MainWindow::updateCopiedStates() {
    for (const auto& row : rows_) {
        row->setCopied(row->accountId() == copied_id_);
    }
}

const Account* MainWindow::findAccount(const std::string& account_id) const {
    const auto& accounts = store_.accounts();
    const auto found =
        std::find_if(accounts.begin(), accounts.end(), [&account_id](const Account& account) {
            return account.id == account_id;
        });
    return found != accounts.end() ? &*found : nullptr;
}

void MainWindow::copyAccount(const std::string& account_id) {
    const Account* account = findAccount(account_id);
    if (account == nullptr) {
        return;
    }

    std::string code;
    try {
        code = totpCode(*account, currentTimePoint());
    } catch (const TotpError&) {
        return;
    }

    GdkClipboard* clipboard = gtk_widget_get_clipboard(GTK_WIDGET(window_));
    gdk_clipboard_set_text(clipboard, code.c_str());

    copied_id_ = account_id;
    updateCopiedStates();
    if (copy_timeout_source_ != 0) {
        g_source_remove(copy_timeout_source_);
    }
    copy_timeout_source_ = g_timeout_add(1200, &MainWindow::onCopyTimeout, this);
}

gboolean MainWindow::onCopyTimeout(gpointer user_data) {
    auto* self = static_cast<MainWindow*>(user_data);
    self->copy_timeout_source_ = 0;
    self->copied_id_.clear();
    self->updateCopiedStates();
    return G_SOURCE_REMOVE;
}

void MainWindow::requestDelete(const std::string& account_id) {
    const Account* account = findAccount(account_id);
    if (account == nullptr) {
        return;
    }

    const std::string title = account->title().empty() ? "this account" : account->title();
    const std::string heading = "Delete " + title + "?";
    const std::string body =
        "This removes " + title + " from this computer. It can't be undone.";

    AdwAlertDialog* alert = ADW_ALERT_DIALOG(adw_alert_dialog_new(heading.c_str(), body.c_str()));
    g_object_ref_sink(alert);
    gtk_widget_add_css_class(GTK_WIDGET(alert), "only2fa-alert");
    adw_alert_dialog_add_response(alert, "cancel", "Cancel");
    adw_alert_dialog_add_response(alert, "delete", "Delete");
    adw_alert_dialog_set_response_appearance(alert, "delete", ADW_RESPONSE_DESTRUCTIVE);
    adw_alert_dialog_set_default_response(alert, "cancel");
    adw_alert_dialog_set_close_response(alert, "cancel");

    auto* request = new PendingRequest{this, account_id};
    adw_alert_dialog_choose(
        alert,
        GTK_WIDGET(window_),
        nullptr,
        &MainWindow::onDeleteResponse,
        request);
    g_object_unref(alert);
}

void MainWindow::onDeleteResponse(GObject* source, GAsyncResult* result, gpointer user_data) {
    std::unique_ptr<PendingRequest> request(static_cast<PendingRequest*>(user_data));
    const char* response =
        adw_alert_dialog_choose_finish(ADW_ALERT_DIALOG(source), result);
    if (g_strcmp0(response, "delete") == 0) {
        request->self->removeAccount(request->account_id);
    }
}

void MainWindow::removeAccount(const std::string& account_id) {
    store_.remove(account_id, [this](const std::optional<std::string>& error) {
        if (error.has_value()) {
            showError("Only2FA", *error);
        }
    });
}

void MainWindow::showError(const std::string& heading, const std::string& body) {
    AdwAlertDialog* alert = ADW_ALERT_DIALOG(adw_alert_dialog_new(heading.c_str(), body.c_str()));
    g_object_ref_sink(alert);
    gtk_widget_add_css_class(GTK_WIDGET(alert), "only2fa-alert");
    adw_alert_dialog_add_response(alert, "ok", "OK");
    adw_alert_dialog_set_default_response(alert, "ok");
    adw_alert_dialog_set_close_response(alert, "ok");

    auto* request = new PendingRequest{this, {}};
    adw_alert_dialog_choose(
        alert,
        GTK_WIDGET(window_),
        nullptr,
        &MainWindow::onAlertDismissed,
        request);
    g_object_unref(alert);
}

void MainWindow::onAlertDismissed(GObject* source, GAsyncResult* result, gpointer user_data) {
    std::unique_ptr<PendingRequest> request(static_cast<PendingRequest*>(user_data));
    (void)adw_alert_dialog_choose_finish(ADW_ALERT_DIALOG(source), result);
}

void MainWindow::showAbout() {
    AdwDialog* dialog = adw_dialog_new();
    gtk_widget_add_css_class(GTK_WIDGET(dialog), "only2fa-about");
    adw_dialog_set_title(dialog, nullptr);
    adw_dialog_set_follows_content_size(dialog, TRUE);
    adw_dialog_set_content_width(dialog, 380);

    GtkWidget* content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_start(content, 24);
    gtk_widget_set_margin_end(content, 24);
    gtk_widget_set_margin_top(content, 24);
    gtk_widget_set_margin_bottom(content, 20);

    GtkWidget* icon = gtk_image_new_from_icon_name("net.cattlecloud.only2fa");
    gtk_image_set_pixel_size(GTK_IMAGE(icon), 72);
    gtk_widget_set_halign(icon, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(content), icon);

    GtkWidget* title = gtk_label_new("Only2FA");
    gtk_widget_add_css_class(title, "about-title");
    gtk_box_append(GTK_BOX(content), title);

    GtkWidget* version = gtk_label_new("Version " ONLY2FA_VERSION);
    gtk_widget_add_css_class(version, "about-version");
    gtk_box_append(GTK_BOX(content), version);

    GtkWidget* description = gtk_label_new(
        "A native Linux two-factor authenticator.\n\n"
        "Accounts are stored in your system keyring.\n\n"
        "No ads. No purchases. No telemetry.");
    gtk_widget_add_css_class(description, "about-description");
    gtk_label_set_justify(GTK_LABEL(description), GTK_JUSTIFY_CENTER);
    gtk_label_set_wrap(GTK_LABEL(description), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(description), 42);
    gtk_widget_set_margin_top(description, 6);
    gtk_box_append(GTK_BOX(content), description);

    GtkWidget* credit = gtk_label_new("CattleCloud LLC  ·  © 2026 CattleCloud LLC");
    gtk_widget_add_css_class(credit, "about-credit");
    gtk_widget_set_margin_top(credit, 8);
    gtk_box_append(GTK_BOX(content), credit);

    GtkWidget* buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(buttons, 10);

    GtkWidget* website_button = gtk_button_new_with_label("Website");
    gtk_widget_add_css_class(website_button, "quiet-button");
    g_signal_connect(
        website_button, "clicked", G_CALLBACK(&MainWindow::onAboutWebsiteClicked), this);
    gtk_box_append(GTK_BOX(buttons), website_button);

    GtkWidget* license_button = gtk_button_new_with_label("License");
    gtk_widget_add_css_class(license_button, "quiet-button");
    g_signal_connect(
        license_button, "clicked", G_CALLBACK(&MainWindow::onAboutLicenseClicked), this);
    gtk_box_append(GTK_BOX(buttons), license_button);

    GtkWidget* spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(spacer, TRUE);
    gtk_box_append(GTK_BOX(buttons), spacer);

    GtkWidget* close_button = gtk_button_new_with_label("Close");
    gtk_widget_add_css_class(close_button, "quiet-button");
    g_signal_connect_swapped(close_button, "clicked", G_CALLBACK(adw_dialog_close), dialog);
    gtk_box_append(GTK_BOX(buttons), close_button);
    gtk_box_append(GTK_BOX(content), buttons);

    adw_dialog_set_child(dialog, content);
    adw_dialog_present(dialog, GTK_WIDGET(window_));
}

void MainWindow::showLicense() {
    AdwDialog* dialog = adw_dialog_new();
    gtk_widget_add_css_class(GTK_WIDGET(dialog), "only2fa-license");
    adw_dialog_set_title(dialog, nullptr);
    adw_dialog_set_follows_content_size(dialog, TRUE);
    adw_dialog_set_content_width(dialog, 440);

    GtkWidget* content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_size_request(content, 420, -1);
    gtk_widget_set_margin_start(content, 20);
    gtk_widget_set_margin_end(content, 20);
    gtk_widget_set_margin_top(content, 20);
    gtk_widget_set_margin_bottom(content, 20);

    GtkWidget* title = gtk_label_new("Only2FA License");
    gtk_widget_add_css_class(title, "dialog-title");
    gtk_label_set_xalign(GTK_LABEL(title), 0.0F);
    gtk_box_append(GTK_BOX(content), title);

    GtkWidget* text_view = gtk_text_view_new();
    gtk_widget_add_css_class(text_view, "license-text");
    gtk_text_view_set_editable(GTK_TEXT_VIEW(text_view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(text_view), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(text_view), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(text_view), 12);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(text_view), 12);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(text_view), 12);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(text_view), 12);

    GError* error = nullptr;
    GBytes* bytes = g_resources_lookup_data(
        "/net/cattlecloud/only2fa/LICENSE", G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
    if (bytes != nullptr) {
        gsize size = 0;
        const char* data = static_cast<const char*>(g_bytes_get_data(bytes, &size));
        gtk_text_buffer_set_text(
            gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view)), data, static_cast<int>(size));
        g_bytes_unref(bytes);
    } else {
        if (error != nullptr) {
            g_error_free(error);
        }
        gtk_text_buffer_set_text(
            gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view)),
            "The license text isn't available in this build.",
            -1);
    }

    GtkWidget* scroller = gtk_scrolled_window_new();
    gtk_widget_add_css_class(scroller, "license-scroll");
    gtk_widget_set_vexpand(scroller, TRUE);
    gtk_scrolled_window_set_policy(
        GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroller), 300);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), text_view);
    gtk_box_append(GTK_BOX(content), scroller);

    GtkWidget* buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget* spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(spacer, TRUE);
    gtk_box_append(GTK_BOX(buttons), spacer);
    GtkWidget* close_button = gtk_button_new_with_label("Close");
    gtk_widget_add_css_class(close_button, "quiet-button");
    g_signal_connect_swapped(close_button, "clicked", G_CALLBACK(adw_dialog_close), dialog);
    gtk_box_append(GTK_BOX(buttons), close_button);
    gtk_box_append(GTK_BOX(content), buttons);

    adw_dialog_set_child(dialog, content);
    adw_dialog_present(dialog, GTK_WIDGET(window_));
}

void MainWindow::openWebsite() {
    openUri(kOnly2faWebsite);
}

void MainWindow::openUri(const char* uri) {
    GtkUriLauncher* launcher = gtk_uri_launcher_new(uri);
    gtk_uri_launcher_launch(
        launcher,
        window_,
        nullptr,
        &MainWindow::onUriLaunched,
        this);
}

void MainWindow::onUriLaunched(GObject* source, GAsyncResult* result, gpointer user_data) {
    auto* self = static_cast<MainWindow*>(user_data);
    GError* error = nullptr;
    const gboolean launched =
        gtk_uri_launcher_launch_finish(GTK_URI_LAUNCHER(source), result, &error);
    if (!launched) {
        if (error != nullptr) {
            g_warning("could not open website: %s", error->message);
            g_error_free(error);
        }
        self->showError(
            "Couldn't Open Link", "Only2FA couldn't open onlylogins.net in your browser.");
    }
    g_object_unref(source);
}

gboolean MainWindow::onTick(gpointer user_data) {
    auto* self = static_cast<MainWindow*>(user_data);
    if (gtk_widget_get_mapped(GTK_WIDGET(self->window_))) {
        const auto now = currentTimePoint();
        for (const auto& row : self->rows_) {
            row->update(now);
        }
    }
    return G_SOURCE_CONTINUE;
}

void MainWindow::onAddClicked(GtkButton*, gpointer user_data) {
    static_cast<MainWindow*>(user_data)->beginAdd();
}

void MainWindow::onAddAccountAction(GSimpleAction*, GVariant*, gpointer user_data) {
    static_cast<MainWindow*>(user_data)->beginAdd();
}

void MainWindow::onRetryClicked(GtkButton*, gpointer user_data) {
    static_cast<MainWindow*>(user_data)->store_.load();
}

void MainWindow::onWebsiteClicked(GtkButton*, gpointer user_data) {
    static_cast<MainWindow*>(user_data)->openUri(kOnlyLoginsWebsite);
}

void MainWindow::onAboutWebsiteClicked(GtkButton*, gpointer user_data) {
    static_cast<MainWindow*>(user_data)->openUri(kOnly2faWebsite);
}

void MainWindow::onAboutLicenseClicked(GtkButton*, gpointer user_data) {
    static_cast<MainWindow*>(user_data)->showLicense();
}

}  // namespace only2fa
