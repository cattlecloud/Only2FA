// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/account.hpp"
#include "core/totp.hpp"
#include "countdown_ring.hpp"

#include <gtk/gtk.h>

#include <cstdint>
#include <functional>
#include <string>

namespace only2fa {

/// One account card. Owns no top-level widget reference; the main window
/// appends widget() to its list and keeps this object alive alongside it.
class AccountRow {
public:
    struct Callbacks {
        std::function<void()> on_copy;
        std::function<void()> on_delete;
    };

    AccountRow(Account account, Callbacks callbacks);
    AccountRow(const AccountRow&) = delete;
    AccountRow& operator=(const AccountRow&) = delete;

    GtkWidget* widget() const { return root_; }
    const std::string& accountId() const { return account_.id; }

    void update(TimePoint now);
    void setCopied(bool copied);

private:
    static void onCopyClicked(GtkButton* button, gpointer user_data);
    static void onDeleteClicked(GtkButton* button, gpointer user_data);
    static void onRowClicked(
        GtkGestureClick* gesture, int n_press, double x, double y, gpointer user_data);
    static void onContextMenu(
        GtkGestureClick* gesture, int n_press, double x, double y, gpointer user_data);
    static void onActionCopy(GSimpleAction* action, GVariant* parameter, gpointer user_data);
    static void onActionDelete(GSimpleAction* action, GVariant* parameter, gpointer user_data);
    static void onMotionEnter(
        GtkEventControllerMotion* controller, double x, double y, gpointer user_data);
    static void onMotionLeave(GtkEventControllerMotion* controller, gpointer user_data);
    static void onCopyFocusEnter(GtkEventControllerFocus* controller, gpointer user_data);
    static void onCopyFocusLeave(GtkEventControllerFocus* controller, gpointer user_data);
    static void onDeleteFocusEnter(GtkEventControllerFocus* controller, gpointer user_data);
    static void onDeleteFocusLeave(GtkEventControllerFocus* controller, gpointer user_data);
    static gboolean onKeyPressed(
        GtkEventControllerKey* controller,
        guint keyval,
        guint keycode,
        GdkModifierType state,
        gpointer user_data);

    void setHovered(bool hovered);
    void updateRevealed();
    void copy();

    Account account_;
    Callbacks callbacks_;

    GtkWidget* root_ = nullptr;
    GtkWidget* code_label_ = nullptr;
    CountdownRing ring_;
    GtkWidget* copy_button_ = nullptr;
    GtkWidget* delete_button_ = nullptr;
    GtkWidget* copy_image_ = nullptr;
    GtkWidget* popover_ = nullptr;

    bool hovered_ = false;
    bool copy_focused_ = false;
    bool delete_focused_ = false;
    bool copied_ = false;
    bool has_code_ = false;
    std::int64_t last_step_ = -1;
    int last_remaining_ = -1;
    std::string code_;
};

}  // namespace only2fa
