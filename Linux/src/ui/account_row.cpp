// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "account_row.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

namespace only2fa {
namespace {

void setClass(GtkWidget* widget, const char* name, bool enabled) {
    if (enabled) {
        gtk_widget_add_css_class(widget, name);
    } else {
        gtk_widget_remove_css_class(widget, name);
    }
}

GtkWidget* makeIcon(const char* icon_name, int size) {
    GtkWidget* image = gtk_image_new_from_icon_name(icon_name);
    gtk_image_set_pixel_size(GTK_IMAGE(image), size);
    return image;
}

void setAccessibleLabel(GtkWidget* widget, const char* label) {
    gtk_accessible_update_property(
        GTK_ACCESSIBLE(widget), GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
}

}  // namespace

AccountRow::AccountRow(Account account, Callbacks callbacks)
    : account_(std::move(account)), callbacks_(std::move(callbacks)) {
    root_ = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(root_, "account-row");
    gtk_widget_set_size_request(root_, -1, 64);
    gtk_widget_set_hexpand(root_, TRUE);
    gtk_widget_set_focusable(root_, TRUE);

    GtkWidget* text_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    gtk_widget_set_hexpand(text_box, TRUE);
    gtk_widget_set_valign(text_box, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(text_box, GTK_ALIGN_FILL);

    const std::string title = account_.title().empty() ? "Account" : account_.title();
    GtkWidget* title_label = gtk_label_new(title.c_str());
    gtk_widget_add_css_class(title_label, "row-title");
    gtk_label_set_xalign(GTK_LABEL(title_label), 0.0F);
    gtk_label_set_ellipsize(GTK_LABEL(title_label), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(title_label), 28);
    gtk_label_set_single_line_mode(GTK_LABEL(title_label), TRUE);
    gtk_box_append(GTK_BOX(text_box), title_label);

    const std::string subtitle = account_.subtitle();
    if (!subtitle.empty()) {
        GtkWidget* subtitle_label = gtk_label_new(subtitle.c_str());
        gtk_widget_add_css_class(subtitle_label, "row-subtitle");
        gtk_label_set_xalign(GTK_LABEL(subtitle_label), 0.0F);
        gtk_label_set_ellipsize(GTK_LABEL(subtitle_label), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(subtitle_label), 30);
        gtk_label_set_single_line_mode(GTK_LABEL(subtitle_label), TRUE);
        gtk_box_append(GTK_BOX(text_box), subtitle_label);
    }
    gtk_box_append(GTK_BOX(root_), text_box);

    code_label_ = gtk_label_new("");
    gtk_widget_add_css_class(code_label_, "otp-code");
    gtk_label_set_xalign(GTK_LABEL(code_label_), 1.0F);
    gtk_label_set_width_chars(GTK_LABEL(code_label_), 9);
    gtk_label_set_single_line_mode(GTK_LABEL(code_label_), TRUE);
    gtk_widget_set_halign(code_label_, GTK_ALIGN_END);
    gtk_widget_set_valign(code_label_, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(root_), code_label_);

    gtk_box_append(GTK_BOX(root_), ring_.widget());

    copy_button_ = gtk_button_new();
    gtk_widget_add_css_class(copy_button_, "row-action");
    gtk_widget_set_valign(copy_button_, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(copy_button_, "Copy code");
    gtk_widget_set_focus_on_click(copy_button_, FALSE);
    copy_image_ = makeIcon("only2fa-copy-symbolic", 13);
    gtk_button_set_child(GTK_BUTTON(copy_button_), copy_image_);
    setAccessibleLabel(copy_button_, "Copy code");
    g_signal_connect(copy_button_, "clicked", G_CALLBACK(&AccountRow::onCopyClicked), this);
    gtk_box_append(GTK_BOX(root_), copy_button_);

    delete_button_ = gtk_button_new();
    gtk_widget_add_css_class(delete_button_, "row-action");
    gtk_widget_add_css_class(delete_button_, "delete");
    gtk_widget_set_valign(delete_button_, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(delete_button_, "Delete account");
    gtk_widget_set_focus_on_click(delete_button_, FALSE);
    gtk_button_set_child(GTK_BUTTON(delete_button_), makeIcon("only2fa-trash-symbolic", 13));
    setAccessibleLabel(delete_button_, "Delete account");
    g_signal_connect(
        delete_button_, "clicked", G_CALLBACK(&AccountRow::onDeleteClicked), this);
    gtk_box_append(GTK_BOX(root_), delete_button_);

    GtkEventController* copy_focus = gtk_event_controller_focus_new();
    g_signal_connect(
        copy_focus, "enter", G_CALLBACK(&AccountRow::onCopyFocusEnter), this);
    g_signal_connect(
        copy_focus, "leave", G_CALLBACK(&AccountRow::onCopyFocusLeave), this);
    gtk_widget_add_controller(copy_button_, copy_focus);

    GtkEventController* delete_focus = gtk_event_controller_focus_new();
    g_signal_connect(
        delete_focus, "enter", G_CALLBACK(&AccountRow::onDeleteFocusEnter), this);
    g_signal_connect(
        delete_focus, "leave", G_CALLBACK(&AccountRow::onDeleteFocusLeave), this);
    gtk_widget_add_controller(delete_button_, delete_focus);

    GtkEventController* motion = gtk_event_controller_motion_new();
    g_signal_connect(motion, "enter", G_CALLBACK(&AccountRow::onMotionEnter), this);
    g_signal_connect(motion, "leave", G_CALLBACK(&AccountRow::onMotionLeave), this);
    gtk_widget_add_controller(root_, motion);

    GtkEventController* keys = gtk_event_controller_key_new();
    g_signal_connect(keys, "key-pressed", G_CALLBACK(&AccountRow::onKeyPressed), this);
    gtk_widget_add_controller(root_, keys);

    GtkGesture* click = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), GDK_BUTTON_PRIMARY);
    g_signal_connect(click, "released", G_CALLBACK(&AccountRow::onRowClicked), this);
    gtk_widget_add_controller(root_, GTK_EVENT_CONTROLLER(click));

    GSimpleActionGroup* actions = g_simple_action_group_new();
    GSimpleAction* copy_action = g_simple_action_new("copy", nullptr);
    g_signal_connect(copy_action, "activate", G_CALLBACK(&AccountRow::onActionCopy), this);
    g_action_map_add_action(G_ACTION_MAP(actions), G_ACTION(copy_action));
    g_object_unref(copy_action);

    GSimpleAction* delete_action = g_simple_action_new("delete", nullptr);
    g_signal_connect(
        delete_action, "activate", G_CALLBACK(&AccountRow::onActionDelete), this);
    g_action_map_add_action(G_ACTION_MAP(actions), G_ACTION(delete_action));
    g_object_unref(delete_action);

    gtk_widget_insert_action_group(root_, "row", G_ACTION_GROUP(actions));
    g_object_unref(actions);

    GMenu* menu = g_menu_new();
    GMenu* copy_section = g_menu_new();
    g_menu_append(copy_section, "Copy Code", "row.copy");
    GMenu* delete_section = g_menu_new();
    g_menu_append(delete_section, "Delete Account", "row.delete");
    g_menu_append_section(menu, nullptr, G_MENU_MODEL(copy_section));
    g_menu_append_section(menu, nullptr, G_MENU_MODEL(delete_section));
    g_object_unref(copy_section);
    g_object_unref(delete_section);

    popover_ = gtk_popover_menu_new_from_model(G_MENU_MODEL(menu));
    gtk_popover_set_has_arrow(GTK_POPOVER(popover_), FALSE);
    gtk_widget_set_halign(popover_, GTK_ALIGN_START);
    gtk_widget_set_parent(popover_, root_);
    g_object_unref(menu);

    GtkGesture* context = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(context), GDK_BUTTON_SECONDARY);
    g_signal_connect(context, "pressed", G_CALLBACK(&AccountRow::onContextMenu), this);
    gtk_widget_add_controller(root_, GTK_EVENT_CONTROLLER(context));

    const std::string accessible =
        "Account " + title + (subtitle.empty() ? "" : ", " + subtitle) +
        ". Press Enter to copy the code, or use the context menu.";
    setAccessibleLabel(root_, accessible.c_str());

    update(currentTimePoint());
}

void AccountRow::update(TimePoint now) {
    const std::int64_t seconds = now.time_since_epoch().count();
    const std::int64_t safe_seconds = seconds < 0 ? 0 : seconds;
    const std::int64_t period = std::max(account_.period, 1);
    const std::int64_t step = safe_seconds / period;

    if (!has_code_ || step != last_step_) {
        try {
            code_ = totpCode(account_, now);
            has_code_ = true;
        } catch (const TotpError&) {
            code_.clear();
            has_code_ = false;
        }
        last_step_ = step;

        const std::string display = has_code_ ? formatCode(code_) : "••• •••";
        if (display != gtk_label_get_text(GTK_LABEL(code_label_))) {
            gtk_label_set_text(GTK_LABEL(code_label_), display.c_str());
        }
    }

    const int remaining = secondsRemaining(account_.period, now);
    if (remaining != last_remaining_) {
        last_remaining_ = remaining;
        ring_.set(remaining, account_.period);
    }
}

void AccountRow::setCopied(bool copied) {
    if (copied_ == copied) {
        return;
    }
    copied_ = copied;
    setClass(copy_button_, "copied", copied);
    gtk_image_set_from_icon_name(
        GTK_IMAGE(copy_image_),
        copied ? "only2fa-check-symbolic" : "only2fa-copy-symbolic");
    gtk_widget_set_tooltip_text(copy_button_, copied ? "Copied" : "Copy code");
    setAccessibleLabel(copy_button_, copied ? "Code copied" : "Copy code");
}

void AccountRow::setHovered(bool hovered) {
    if (hovered_ == hovered) {
        return;
    }
    hovered_ = hovered;
    setClass(root_, "hovered", hovered);
    updateRevealed();
}

void AccountRow::updateRevealed() {
    setClass(copy_button_, "revealed", hovered_ || copy_focused_);
    setClass(delete_button_, "revealed", hovered_ || delete_focused_);
}

void AccountRow::copy() {
    if (callbacks_.on_copy) {
        callbacks_.on_copy();
    }
}

void AccountRow::onCopyClicked(GtkButton*, gpointer user_data) {
    static_cast<AccountRow*>(user_data)->copy();
}

void AccountRow::onDeleteClicked(GtkButton*, gpointer user_data) {
    auto* self = static_cast<AccountRow*>(user_data);
    if (self->callbacks_.on_delete) {
        self->callbacks_.on_delete();
    }
}

void AccountRow::onRowClicked(
    GtkGestureClick*, int, double, double, gpointer user_data) {
    static_cast<AccountRow*>(user_data)->copy();
}

void AccountRow::onContextMenu(
    GtkGestureClick* gesture, int, double x, double y, gpointer user_data) {
    auto* self = static_cast<AccountRow*>(user_data);
    const GdkRectangle rectangle{
        static_cast<int>(x),
        static_cast<int>(y),
        1,
        1,
    };
    gtk_popover_set_pointing_to(GTK_POPOVER(self->popover_), &rectangle);
    gtk_popover_popup(GTK_POPOVER(self->popover_));
    (void)gesture;
}

void AccountRow::onActionCopy(GSimpleAction*, GVariant*, gpointer user_data) {
    static_cast<AccountRow*>(user_data)->copy();
}

void AccountRow::onActionDelete(GSimpleAction*, GVariant*, gpointer user_data) {
    auto* self = static_cast<AccountRow*>(user_data);
    if (self->callbacks_.on_delete) {
        self->callbacks_.on_delete();
    }
}

void AccountRow::onMotionEnter(
    GtkEventControllerMotion*, double, double, gpointer user_data) {
    static_cast<AccountRow*>(user_data)->setHovered(true);
}

void AccountRow::onMotionLeave(GtkEventControllerMotion*, gpointer user_data) {
    static_cast<AccountRow*>(user_data)->setHovered(false);
}

void AccountRow::onCopyFocusEnter(GtkEventControllerFocus*, gpointer user_data) {
    auto* self = static_cast<AccountRow*>(user_data);
    self->copy_focused_ = true;
    self->updateRevealed();
}

void AccountRow::onCopyFocusLeave(GtkEventControllerFocus*, gpointer user_data) {
    auto* self = static_cast<AccountRow*>(user_data);
    self->copy_focused_ = false;
    self->updateRevealed();
}

void AccountRow::onDeleteFocusEnter(GtkEventControllerFocus*, gpointer user_data) {
    auto* self = static_cast<AccountRow*>(user_data);
    self->delete_focused_ = true;
    self->updateRevealed();
}

void AccountRow::onDeleteFocusLeave(GtkEventControllerFocus*, gpointer user_data) {
    auto* self = static_cast<AccountRow*>(user_data);
    self->delete_focused_ = false;
    self->updateRevealed();
}

gboolean AccountRow::onKeyPressed(
    GtkEventControllerKey*,
    guint keyval,
    guint,
    GdkModifierType state,
    gpointer user_data) {
    auto* self = static_cast<AccountRow*>(user_data);
    GtkWidget* focus = gtk_root_get_focus(GTK_ROOT(self->root_));
    if (focus != self->root_) {
        return FALSE;
    }

    const bool control = (state & GDK_CONTROL_MASK) != 0;
    if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter || keyval == GDK_KEY_space ||
        (control && (keyval == GDK_KEY_c || keyval == GDK_KEY_C))) {
        self->copy();
        return TRUE;
    }
    if (keyval == GDK_KEY_Delete || keyval == GDK_KEY_KP_Delete) {
        if (self->callbacks_.on_delete) {
            self->callbacks_.on_delete();
        }
        return TRUE;
    }
    return FALSE;
}

}  // namespace only2fa
