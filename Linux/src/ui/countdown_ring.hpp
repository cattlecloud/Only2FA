// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <gtk/gtk.h>

namespace only2fa {

/// The small circular countdown drawn at the end of each account row.
class CountdownRing {
public:
    CountdownRing();
    CountdownRing(const CountdownRing&) = delete;
    CountdownRing& operator=(const CountdownRing&) = delete;

    GtkWidget* widget() const { return widget_; }
    void set(int remaining, int period);

private:
    static void draw(
        GtkDrawingArea* area, cairo_t* cr, int width, int height, gpointer user_data);
    void drawRing(cairo_t* cr, int width, int height) const;

    GtkWidget* widget_ = nullptr;
    int remaining_ = 30;
    int period_ = 30;
};

}  // namespace only2fa
