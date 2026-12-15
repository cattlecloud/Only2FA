// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "add_account_dialog.hpp"

#include <algorithm>
#include <chrono>
#include <memory>
#include <utility>

namespace only2fa {
namespace {

bool isSpace(char character) {
    switch (character) {
        case ' ':
        case '\t':
        case '\n':
        case '\r':
        case '\f':
        case '\v':
            return true;
        default:
            return false;
    }
}

GtkWidget* makeFieldLabel(const char* text) {
    GtkWidget* label = gtk_label_new(text);
    gtk_widget_add_css_class(label, "field-label");
    gtk_label_set_xalign(GTK_LABEL(label), 0.0F);
    return label;
}

void setAccessibleLabel(GtkWidget* widget, const char* label) {
    gtk_accessible_update_property(
        GTK_ACCESSIBLE(widget), GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
}

}  // namespace

AddAccountDialog::AddAccountDialog(
    GtkWindow* parent, AccountStore& store, std::function<void()> on_closed)
    : parent_(parent), store_(store), on_closed_(std::move(on_closed)) {
    dialog_ = adw_dialog_new();
    // Keep our own reference so the dialog survives being closed and can be
    // presented again on the next Ctrl+N.
    g_object_ref_sink(dialog_);
    gtk_widget_add_css_class(GTK_WIDGET(dialog_), "add-account");
    adw_dialog_set_title(dialog_, nullptr);
    adw_dialog_set_can_close(dialog_, TRUE);
    adw_dialog_set_follows_content_size(dialog_, TRUE);
    adw_dialog_set_content_width(dialog_, 440);
    g_signal_connect(dialog_, "closed", G_CALLBACK(&AddAccountDialog::onDialogClosed), this);

    GtkWidget* content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_size_request(content, 420, -1);
    gtk_widget_set_margin_start(content, 20);
    gtk_widget_set_margin_end(content, 20);
    gtk_widget_set_margin_top(content, 20);
    gtk_widget_set_margin_bottom(content, 20);

    GtkWidget* heading = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget* title = gtk_label_new("Add Account");
    gtk_widget_add_css_class(title, "dialog-title");
    gtk_label_set_xalign(GTK_LABEL(title), 0.0F);
    GtkWidget* subtitle =
        gtk_label_new("Paste the setup key from the service. A setup link also works.");
    gtk_widget_add_css_class(subtitle, "dialog-subtitle");
    gtk_label_set_xalign(GTK_LABEL(subtitle), 0.0F);
    gtk_label_set_wrap(GTK_LABEL(subtitle), TRUE);
    gtk_label_set_wrap_mode(GTK_LABEL(subtitle), PANGO_WRAP_WORD_CHAR);
    gtk_box_append(GTK_BOX(heading), title);
    gtk_box_append(GTK_BOX(heading), subtitle);
    gtk_box_append(GTK_BOX(content), heading);

    // Setup key field.
    GtkWidget* setup_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget* setup_header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget* setup_label = makeFieldLabel("SETUP KEY");
    gtk_box_append(GTK_BOX(setup_header), setup_label);
    GtkWidget* setup_spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(setup_spacer, TRUE);
    gtk_box_append(GTK_BOX(setup_header), setup_spacer);
    paste_button_ = gtk_button_new_with_label("Paste");
    gtk_widget_add_css_class(paste_button_, "paste-button");
    gtk_widget_set_valign(paste_button_, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(paste_button_, "Paste from the clipboard");
    g_signal_connect(paste_button_, "clicked", G_CALLBACK(&AddAccountDialog::onPasteClicked), this);
    gtk_box_append(GTK_BOX(setup_header), paste_button_);
    gtk_box_append(GTK_BOX(setup_box), setup_header);

    setup_scroller_ = gtk_scrolled_window_new();
    gtk_widget_add_css_class(setup_scroller_, "setup-input");
    gtk_scrolled_window_set_policy(
        GTK_SCROLLED_WINDOW(setup_scroller_), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(setup_scroller_), 44);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(setup_scroller_), 78);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(setup_scroller_), TRUE);

    setup_view_ = GTK_TEXT_VIEW(gtk_text_view_new());
    gtk_widget_add_css_class(GTK_WIDGET(setup_view_), "setup-text");
    gtk_text_view_set_wrap_mode(setup_view_, GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_accepts_tab(setup_view_, FALSE);
    gtk_text_view_set_left_margin(setup_view_, 10);
    gtk_text_view_set_right_margin(setup_view_, 10);
    gtk_text_view_set_top_margin(setup_view_, 10);
    gtk_text_view_set_bottom_margin(setup_view_, 10);
    setup_buffer_ = gtk_text_view_get_buffer(setup_view_);
    g_signal_connect(setup_buffer_, "changed", G_CALLBACK(&AddAccountDialog::onBufferChanged), this);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(setup_scroller_), GTK_WIDGET(setup_view_));
    setAccessibleLabel(GTK_WIDGET(setup_view_), "Setup key or setup link");

    GtkEventController* setup_focus = gtk_event_controller_focus_new();
    g_signal_connect(
        setup_focus, "enter", G_CALLBACK(&AddAccountDialog::onSetupFocusEnter), this);
    g_signal_connect(
        setup_focus, "leave", G_CALLBACK(&AddAccountDialog::onSetupFocusLeave), this);
    gtk_widget_add_controller(GTK_WIDGET(setup_view_), setup_focus);

    GtkWidget* setup_overlay = gtk_overlay_new();
    gtk_overlay_set_child(GTK_OVERLAY(setup_overlay), setup_scroller_);
    placeholder_ = gtk_label_new("JBSWY3DPEHPK3PXP");
    gtk_widget_add_css_class(placeholder_, "input-placeholder");
    gtk_widget_set_halign(placeholder_, GTK_ALIGN_START);
    gtk_widget_set_valign(placeholder_, GTK_ALIGN_START);
    gtk_widget_set_margin_start(placeholder_, 10);
    gtk_widget_set_margin_top(placeholder_, 10);
    gtk_widget_set_can_target(placeholder_, FALSE);
    gtk_widget_set_can_focus(placeholder_, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(setup_overlay), placeholder_);
    gtk_box_append(GTK_BOX(setup_box), setup_overlay);
    gtk_box_append(GTK_BOX(content), setup_box);

    // Issuer and account name.
    GtkWidget* fields = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_set_homogeneous(GTK_BOX(fields), TRUE);

    GtkWidget* issuer_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_hexpand(issuer_box, TRUE);
    gtk_box_append(GTK_BOX(issuer_box), makeFieldLabel("ISSUER"));
    issuer_entry_ = GTK_ENTRY(gtk_entry_new());
    gtk_widget_add_css_class(GTK_WIDGET(issuer_entry_), "text-input");
    gtk_entry_set_placeholder_text(issuer_entry_, "Gmail");
    gtk_widget_set_hexpand(GTK_WIDGET(issuer_entry_), TRUE);
    setAccessibleLabel(GTK_WIDGET(issuer_entry_), "Issuer");
    g_signal_connect(
        issuer_entry_, "changed", G_CALLBACK(&AddAccountDialog::onIssuerChanged), this);
    g_signal_connect(issuer_entry_, "activate", G_CALLBACK(&AddAccountDialog::onActivate), this);
    gtk_box_append(GTK_BOX(issuer_box), GTK_WIDGET(issuer_entry_));
    gtk_box_append(GTK_BOX(fields), issuer_box);

    GtkWidget* name_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_hexpand(name_box, TRUE);
    gtk_box_append(GTK_BOX(name_box), makeFieldLabel("ACCOUNT"));
    name_entry_ = GTK_ENTRY(gtk_entry_new());
    gtk_widget_add_css_class(GTK_WIDGET(name_entry_), "text-input");
    gtk_entry_set_placeholder_text(name_entry_, "you@example.com");
    gtk_widget_set_hexpand(GTK_WIDGET(name_entry_), TRUE);
    setAccessibleLabel(GTK_WIDGET(name_entry_), "Account");
    g_signal_connect(
        name_entry_, "changed", G_CALLBACK(&AddAccountDialog::onNameChanged), this);
    g_signal_connect(name_entry_, "activate", G_CALLBACK(&AddAccountDialog::onActivate), this);
    gtk_box_append(GTK_BOX(name_box), GTK_WIDGET(name_entry_));
    gtk_box_append(GTK_BOX(fields), name_box);

    gtk_box_append(GTK_BOX(content), fields);

    message_label_ = gtk_label_new("");
    gtk_widget_add_css_class(message_label_, "form-message");
    gtk_label_set_xalign(GTK_LABEL(message_label_), 0.0F);
    gtk_label_set_wrap(GTK_LABEL(message_label_), TRUE);
    gtk_label_set_wrap_mode(GTK_LABEL(message_label_), PANGO_WRAP_WORD_CHAR);
    gtk_widget_set_visible(message_label_, FALSE);
    gtk_box_append(GTK_BOX(content), message_label_);

    GtkWidget* buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_margin_top(buttons, 4);
    GtkWidget* button_spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(button_spacer, TRUE);
    gtk_box_append(GTK_BOX(buttons), button_spacer);

    cancel_button_ = gtk_button_new_with_label("Cancel");
    gtk_widget_add_css_class(cancel_button_, "quiet-button");
    g_signal_connect(cancel_button_, "clicked", G_CALLBACK(&AddAccountDialog::onCancelClicked), this);
    gtk_box_append(GTK_BOX(buttons), cancel_button_);

    add_button_ = gtk_button_new_with_label("Add");
    gtk_widget_add_css_class(add_button_, "brass-button");
    g_signal_connect(add_button_, "clicked", G_CALLBACK(&AddAccountDialog::onAddClicked), this);
    gtk_box_append(GTK_BOX(buttons), add_button_);
    gtk_box_append(GTK_BOX(content), buttons);

    adw_dialog_set_child(dialog_, content);
    adw_dialog_set_default_widget(dialog_, add_button_);
    adw_dialog_set_focus(dialog_, GTK_WIDGET(setup_view_));
    setSubmitting(false);
    reset();
}

AddAccountDialog::~AddAccountDialog() {
    if (dialog_ != nullptr) {
        g_object_unref(dialog_);
        dialog_ = nullptr;
    }
}

void AddAccountDialog::present() {
    reset();
    open_ = true;
    adw_dialog_set_focus(dialog_, GTK_WIDGET(setup_view_));
    adw_dialog_present(dialog_, GTK_WIDGET(parent_));
    g_timeout_add(100, &AddAccountDialog::onPrefillTimeout, this);
    g_timeout_add(60, &AddAccountDialog::onFocusTimeout, this);
}

void AddAccountDialog::reset() {
    error_.clear();
    parsed_.reset();
    setInputText("");
    gtk_editable_set_text(GTK_EDITABLE(issuer_entry_), "");
    gtk_editable_set_text(GTK_EDITABLE(name_entry_), "");
    setMessage("", false);
    setSubmitting(false);
    updateFormState();
}

void AddAccountDialog::setInputText(const std::string& text) {
    gtk_text_buffer_set_text(setup_buffer_, text.c_str(), -1);
}

std::string AddAccountDialog::rawInput() const {
    GtkTextIter start;
    GtkTextIter end;
    gtk_text_buffer_get_bounds(setup_buffer_, &start, &end);
    gchar* text = gtk_text_buffer_get_text(setup_buffer_, &start, &end, TRUE);
    std::string result = text != nullptr ? text : "";
    g_free(text);
    return result;
}

std::string AddAccountDialog::trimmed(const char* text) {
    if (text == nullptr) {
        return std::string();
    }
    const std::string_view view(text);
    std::size_t begin = 0;
    std::size_t end = view.size();
    while (begin < end && isSpace(view[begin])) {
        ++begin;
    }
    while (end > begin && isSpace(view[end - 1])) {
        --end;
    }
    return std::string(view.substr(begin, end - begin));
}

void AddAccountDialog::updateFromInput(const std::string& raw) {
    const bool empty = trimmed(raw.c_str()).empty();
    gtk_widget_set_visible(placeholder_, empty);
    if (empty) {
        parsed_.reset();
        error_.clear();
        updateFormState();
        return;
    }

    try {
        const OtpAuth value = parseOtpAuth(raw);
        parsed_ = value;
        error_.clear();

        if (value.issuer.empty()) {
            gtk_editable_set_text(GTK_EDITABLE(issuer_entry_), value.name.c_str());
            gtk_editable_set_text(GTK_EDITABLE(name_entry_), "");
        } else {
            gtk_editable_set_text(GTK_EDITABLE(issuer_entry_), value.issuer.c_str());
            gtk_editable_set_text(GTK_EDITABLE(name_entry_), value.name.c_str());
        }
    } catch (const OtpAuthError& parse_error) {
        parsed_.reset();
        error_ = parse_error.what();
    }
    updateFormState();
}

void AddAccountDialog::updateFormState() {
    if (submitting_) {
        gtk_widget_set_sensitive(add_button_, FALSE);
        return;
    }

    const bool has_issuer = !trimmed(gtk_editable_get_text(GTK_EDITABLE(issuer_entry_))).empty();
    const bool can_add = parsed_.has_value() && has_issuer;
    gtk_widget_set_sensitive(add_button_, can_add);

    if (!error_.empty()) {
        setMessage(error_, true);
    } else if (parsed_.has_value()) {
        setMessage(parsed_->summary(), false);
    } else {
        setMessage("", false);
    }
}

void AddAccountDialog::setMessage(const std::string& text, bool is_error) {
    gtk_label_set_text(GTK_LABEL(message_label_), text.c_str());
    gtk_widget_set_visible(message_label_, !text.empty());
    if (is_error) {
        gtk_widget_remove_css_class(message_label_, "hint");
        gtk_widget_add_css_class(message_label_, "error");
    } else {
        gtk_widget_remove_css_class(message_label_, "error");
        gtk_widget_add_css_class(message_label_, "hint");
    }
}

void AddAccountDialog::setSubmitting(bool submitting) {
    submitting_ = submitting;
    gtk_widget_set_sensitive(GTK_WIDGET(setup_view_), !submitting);
    gtk_widget_set_sensitive(GTK_WIDGET(issuer_entry_), !submitting);
    gtk_widget_set_sensitive(GTK_WIDGET(name_entry_), !submitting);
    gtk_widget_set_sensitive(paste_button_, !submitting);
    gtk_widget_set_sensitive(cancel_button_, !submitting);
    adw_dialog_set_can_close(dialog_, !submitting);
    updateFormState();
}

void AddAccountDialog::submit() {
    if (submitting_ || !parsed_.has_value()) {
        return;
    }
    const std::string issuer =
        trimmed(gtk_editable_get_text(GTK_EDITABLE(issuer_entry_)));
    if (issuer.empty()) {
        return;
    }

    Account account;
    account.id = newAccountId();
    account.issuer = issuer;
    account.name = trimmed(gtk_editable_get_text(GTK_EDITABLE(name_entry_)));
    account.secret = parsed_->secret;
    account.algorithm = parsed_->algorithm;
    account.digits = parsed_->digits;
    account.period = parsed_->period;
    // The keyring payload stores whole seconds, so keep the in-memory value at
    // the same precision and avoid reordering accounts after a restart.
    account.createdAt =
        std::chrono::time_point_cast<std::chrono::seconds>(std::chrono::system_clock::now());

    error_.clear();
    setSubmitting(true);
    store_.add(account, [this](const std::optional<std::string>& error) {
        handleAddResult(error);
    });
}

void AddAccountDialog::handleAddResult(const std::optional<std::string>& error) {
    if (!open_) {
        return;
    }
    if (error.has_value()) {
        error_ = *error;
        setSubmitting(false);
        updateFormState();
        return;
    }

    submitting_ = false;
    open_ = false;
    adw_dialog_force_close(dialog_);
}

void AddAccountDialog::readClipboard(bool prefill_only) {
    GdkClipboard* clipboard = gtk_widget_get_clipboard(GTK_WIDGET(parent_));
    auto* request = new ClipboardRequest{this, prefill_only};
    gdk_clipboard_read_text_async(clipboard, nullptr, &AddAccountDialog::onClipboardRead, request);
}

void AddAccountDialog::onBufferChanged(GtkTextBuffer*, gpointer user_data) {
    auto* self = static_cast<AddAccountDialog*>(user_data);
    self->updateFromInput(self->rawInput());
}

void AddAccountDialog::onIssuerChanged(GtkEditable*, gpointer user_data) {
    static_cast<AddAccountDialog*>(user_data)->updateFormState();
}

void AddAccountDialog::onNameChanged(GtkEditable*, gpointer user_data) {
    static_cast<AddAccountDialog*>(user_data)->updateFormState();
}

void AddAccountDialog::onActivate(GtkEntry*, gpointer user_data) {
    static_cast<AddAccountDialog*>(user_data)->submit();
}

void AddAccountDialog::onPasteClicked(GtkButton*, gpointer user_data) {
    static_cast<AddAccountDialog*>(user_data)->readClipboard(false);
}

void AddAccountDialog::onCancelClicked(GtkButton*, gpointer user_data) {
    auto* self = static_cast<AddAccountDialog*>(user_data);
    if (!self->submitting_) {
        adw_dialog_close(self->dialog_);
    }
}

void AddAccountDialog::onAddClicked(GtkButton*, gpointer user_data) {
    static_cast<AddAccountDialog*>(user_data)->submit();
}

void AddAccountDialog::onSetupFocusEnter(GtkEventControllerFocus*, gpointer user_data) {
    auto* self = static_cast<AddAccountDialog*>(user_data);
    gtk_widget_add_css_class(self->setup_scroller_, "focused");
}

void AddAccountDialog::onSetupFocusLeave(GtkEventControllerFocus*, gpointer user_data) {
    auto* self = static_cast<AddAccountDialog*>(user_data);
    gtk_widget_remove_css_class(self->setup_scroller_, "focused");
}

void AddAccountDialog::onDialogClosed(AdwDialog*, gpointer user_data) {
    auto* self = static_cast<AddAccountDialog*>(user_data);
    self->open_ = false;
    if (self->on_closed_) {
        self->on_closed_();
    }
}

gboolean AddAccountDialog::onPrefillTimeout(gpointer user_data) {
    auto* self = static_cast<AddAccountDialog*>(user_data);
    if (self->open_ && trimmed(self->rawInput().c_str()).empty()) {
        self->readClipboard(true);
    }
    return G_SOURCE_REMOVE;
}

gboolean AddAccountDialog::onFocusTimeout(gpointer user_data) {
    auto* self = static_cast<AddAccountDialog*>(user_data);
    if (self->open_ && !self->submitting_) {
        gtk_widget_grab_focus(GTK_WIDGET(self->setup_view_));
    }
    return G_SOURCE_REMOVE;
}

void AddAccountDialog::onClipboardRead(GObject* source, GAsyncResult* result, gpointer user_data) {
    std::unique_ptr<ClipboardRequest> request(static_cast<ClipboardRequest*>(user_data));
    auto* self = request->self;

    GError* error = nullptr;
    gchar* text = gdk_clipboard_read_text_finish(GDK_CLIPBOARD(source), result, &error);
    if (error != nullptr) {
        g_error_free(error);
    }
    if (!self->open_ || self->submitting_ || text == nullptr) {
        g_free(text);
        return;
    }

    const std::string candidate = trimmed(text);
    g_free(text);
    if (candidate.empty()) {
        return;
    }

    if (request->prefill_only) {
        if (!trimmed(self->rawInput().c_str()).empty()) {
            return;
        }
        try {
            (void)parseOtpAuth(candidate);
        } catch (const OtpAuthError&) {
            return;
        }
    }

    const std::string before = self->rawInput();
    if (before == candidate) {
        return;
    }
    self->setInputText(candidate);
    self->updateFromInput(self->rawInput());
}

}  // namespace only2fa
