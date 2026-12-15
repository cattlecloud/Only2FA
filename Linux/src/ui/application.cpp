// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "application.hpp"

namespace only2fa {
namespace {

GtkStyleProvider* makeStyleProvider() {
    GtkCssProvider* provider = gtk_css_provider_new();
    gtk_css_provider_load_from_resource(provider, "/net/cattlecloud/only2fa/style.css");
    return GTK_STYLE_PROVIDER(provider);
}

}  // namespace

Application::Application(AdwApplication* application) : application_(application) {
    g_signal_connect(application_, "startup", G_CALLBACK(&Application::onStartup), this);
    g_signal_connect(application_, "activate", G_CALLBACK(&Application::onActivate), this);
}

Application::~Application() {
    window_.reset();
}

void Application::onStartup(GtkApplication* application, gpointer user_data) {
    auto* self = static_cast<Application*>(user_data);

    adw_style_manager_set_color_scheme(
        adw_style_manager_get_default(), ADW_COLOR_SCHEME_FORCE_DARK);
    g_set_application_name("Only2FA");

    GdkDisplay* display = gdk_display_get_default();
    if (display != nullptr) {
        GtkIconTheme* icon_theme = gtk_icon_theme_get_for_display(display);
        gtk_icon_theme_add_resource_path(icon_theme, "/net/cattlecloud/only2fa/icons");
    }

    GtkStyleProvider* provider = makeStyleProvider();
    gtk_style_context_add_provider_for_display(
        display, provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);

    self->installActions();

    const char* add_accels[] = {"<Control>n", nullptr};
    gtk_application_set_accels_for_action(application, "win.add-account", add_accels);
    const char* quit_accels[] = {"<Control>q", nullptr};
    gtk_application_set_accels_for_action(application, "app.quit", quit_accels);
}

void Application::installActions() {
    GSimpleAction* about = g_simple_action_new("about", nullptr);
    g_signal_connect(about, "activate", G_CALLBACK(&Application::onAbout), this);
    g_action_map_add_action(G_ACTION_MAP(application_), G_ACTION(about));
    g_object_unref(about);

    GSimpleAction* license = g_simple_action_new("license", nullptr);
    g_signal_connect(license, "activate", G_CALLBACK(&Application::onLicense), this);
    g_action_map_add_action(G_ACTION_MAP(application_), G_ACTION(license));
    g_object_unref(license);

    GSimpleAction* website = g_simple_action_new("website", nullptr);
    g_signal_connect(website, "activate", G_CALLBACK(&Application::onWebsite), this);
    g_action_map_add_action(G_ACTION_MAP(application_), G_ACTION(website));
    g_object_unref(website);

    GSimpleAction* quit = g_simple_action_new("quit", nullptr);
    g_signal_connect(quit, "activate", G_CALLBACK(&Application::onQuit), this);
    g_action_map_add_action(G_ACTION_MAP(application_), G_ACTION(quit));
    g_object_unref(quit);
}

void Application::onActivate(GtkApplication* application, gpointer user_data) {
    auto* self = static_cast<Application*>(user_data);
    if (!self->window_) {
        self->window_ = std::make_unique<MainWindow>(application, self->store_);
    }
    self->window_->present();
    self->window_->start();
}

void Application::onAbout(GSimpleAction*, GVariant*, gpointer user_data) {
    auto* self = static_cast<Application*>(user_data);
    if (self->window_) {
        self->window_->showAbout();
    }
}

void Application::onLicense(GSimpleAction*, GVariant*, gpointer user_data) {
    auto* self = static_cast<Application*>(user_data);
    if (self->window_) {
        self->window_->showLicense();
    }
}

void Application::onWebsite(GSimpleAction*, GVariant*, gpointer user_data) {
    auto* self = static_cast<Application*>(user_data);
    if (self->window_) {
        self->window_->openWebsite();
    }
}

void Application::onQuit(GSimpleAction*, GVariant*, gpointer user_data) {
    auto* self = static_cast<Application*>(user_data);
    g_application_quit(G_APPLICATION(self->application_));
}

}  // namespace only2fa
