// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "core/account_store.hpp"
#include "core/otpauth.hpp"

#include <adwaita.h>

#include <functional>
#include <optional>
#include <string>

namespace only2fa {

/// The modal add-account sheet. The object is owned by MainWindow and keeps
/// one AdwDialog that can be presented repeatedly.
class AddAccountDialog {
public:
    AddAccountDialog(GtkWindow* parent, AccountStore& store, std::function<void()> on_closed);
    AddAccountDialog(const AddAccountDialog&) = delete;
    AddAccountDialog& operator=(const AddAccountDialog&) = delete;
    ~AddAccountDialog();

    void present();
    bool isOpen() const { return open_; }

private:
    struct ClipboardRequest {
        AddAccountDialog* self = nullptr;
        bool prefill_only = false;
    };

    static void onBufferChanged(GtkTextBuffer* buffer, gpointer user_data);
    static void onIssuerChanged(GtkEditable* editable, gpointer user_data);
    static void onNameChanged(GtkEditable* editable, gpointer user_data);
    static void onActivate(GtkEntry* entry, gpointer user_data);
    static void onPasteClicked(GtkButton* button, gpointer user_data);
    static void onCancelClicked(GtkButton* button, gpointer user_data);
    static void onAddClicked(GtkButton* button, gpointer user_data);
    static void onSetupFocusEnter(GtkEventControllerFocus* controller, gpointer user_data);
    static void onSetupFocusLeave(GtkEventControllerFocus* controller, gpointer user_data);
    static void onDialogClosed(AdwDialog* dialog, gpointer user_data);
    static gboolean onPrefillTimeout(gpointer user_data);
    static gboolean onFocusTimeout(gpointer user_data);
    static void onClipboardRead(GObject* source, GAsyncResult* result, gpointer user_data);

    std::string rawInput() const;
    void setInputText(const std::string& text);
    void updateFromInput(const std::string& raw);
    void updateFormState();
    void setMessage(const std::string& text, bool is_error);
    void setSubmitting(bool submitting);
    void submit();
    void handleAddResult(const std::optional<std::string>& error);
    void readClipboard(bool prefill_only);
    void reset();
    static std::string trimmed(const char* text);

    GtkWindow* parent_ = nullptr;
    AccountStore& store_;
    std::function<void()> on_closed_;
    AdwDialog* dialog_ = nullptr;

    GtkTextView* setup_view_ = nullptr;
    GtkTextBuffer* setup_buffer_ = nullptr;
    GtkWidget* setup_scroller_ = nullptr;
    GtkWidget* placeholder_ = nullptr;
    GtkEntry* issuer_entry_ = nullptr;
    GtkEntry* name_entry_ = nullptr;
    GtkWidget* message_label_ = nullptr;
    GtkWidget* paste_button_ = nullptr;
    GtkWidget* cancel_button_ = nullptr;
    GtkWidget* add_button_ = nullptr;

    std::optional<OtpAuth> parsed_;
    std::string error_;
    bool open_ = false;
    bool submitting_ = false;
};

}  // namespace only2fa
