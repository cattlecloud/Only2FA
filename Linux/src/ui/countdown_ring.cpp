// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "countdown_ring.hpp"

#include <pango/pangocairo.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace only2fa {
namespace {

constexpr double kPi = 3.14159265358979323846;

void setSourceRgba(cairo_t* cr, unsigned int hex, double alpha = 1.0) {
    cairo_set_source_rgba(
        cr,
        static_cast<double>((hex >> 16U) & 0xffU) / 255.0,
        static_cast<double>((hex >> 8U) & 0xffU) / 255.0,
        static_cast<double>(hex & 0xffU) / 255.0,
        alpha);
}

}  // namespace

CountdownRing::CountdownRing() {
    widget_ = gtk_drawing_area_new();
    gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(widget_), 26);
    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(widget_), 26);
    gtk_widget_set_halign(widget_, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(widget_, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(widget_, "Seconds remaining");
    gtk_drawing_area_set_draw_func(
        GTK_DRAWING_AREA(widget_), &CountdownRing::draw, this, nullptr);
}

void CountdownRing::set(int remaining, int period) {
    if (remaining == remaining_ && period == period_) {
        return;
    }
    remaining_ = remaining;
    period_ = period;
    gtk_widget_queue_draw(widget_);
}

void CountdownRing::draw(
    GtkDrawingArea*,
    cairo_t* cr,
    int width,
    int height,
    gpointer user_data) {
    static_cast<CountdownRing*>(user_data)->drawRing(cr, width, height);
}

void CountdownRing::drawRing(cairo_t* cr, int width, int height) const {
    const double center_x = static_cast<double>(width) / 2.0;
    const double center_y = static_cast<double>(height) / 2.0;
    const double radius = std::max(1.0, std::min(width, height) / 2.0 - 1.0);
    const double line_width = 2.0;

    cairo_set_line_width(cr, line_width);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

    setSourceRgba(cr, 0xffffff, 0.075);
    cairo_arc(cr, center_x, center_y, radius, 0.0, 2.0 * kPi);
    cairo_stroke(cr);

    const double progress =
        std::clamp(static_cast<double>(remaining_) / static_cast<double>(std::max(period_, 1)),
                   0.001,
                   1.0);
    cairo_set_source_rgba(cr, 0, 0, 0, 0);
    if (remaining_ <= 5) {
        setSourceRgba(cr, 0xe58a70);
    } else {
        setSourceRgba(cr, 0xe0a04a);
    }
    cairo_arc(
        cr,
        center_x,
        center_y,
        radius,
        -kPi / 2.0,
        -kPi / 2.0 + 2.0 * kPi * progress);
    cairo_stroke(cr);

    PangoLayout* layout = pango_cairo_create_layout(cr);
    PangoFontDescription* font = pango_font_description_from_string("Monospace");
    pango_font_description_set_absolute_size(font, 9.0 * PANGO_SCALE);
    pango_font_description_set_weight(font, PANGO_WEIGHT_SEMIBOLD);
    pango_layout_set_font_description(layout, font);
    pango_font_description_free(font);

    const std::string text = std::to_string(remaining_);
    pango_layout_set_text(layout, text.c_str(), -1);
    int text_width = 0;
    int text_height = 0;
    pango_layout_get_pixel_size(layout, &text_width, &text_height);

    setSourceRgba(cr, 0xb8a98f);
    cairo_move_to(
        cr,
        center_x - static_cast<double>(text_width) / 2.0,
        center_y - static_cast<double>(text_height) / 2.0);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
}

}  // namespace only2fa
