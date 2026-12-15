// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/application.hpp"

#include <adwaita.h>

int main(int argc, char** argv) {
    g_set_prgname("only2fa");

    AdwApplication* application =
        adw_application_new("net.cattlecloud.only2fa", G_APPLICATION_DEFAULT_FLAGS);
    if (application == nullptr) {
        return 1;
    }

    int status = 0;
    {
        only2fa::Application controller(application);
        status = g_application_run(G_APPLICATION(application), argc, argv);
        // Let GtkApplication dispose of its windows while the controller is
        // still alive to receive any widget callbacks emitted during teardown.
        g_object_unref(application);
    }
    return status;
}
