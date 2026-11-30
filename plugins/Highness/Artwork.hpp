/*
 * Highness - pedal artwork, drawn with cairo.
 *
 * Shared by the scalable plugin UI (UIHighness.cpp) and by the modgui
 * renderer (tools/render_modgui.cpp), so the desktop GUI and the modgui
 * look the same. Everything is drawn in a fixed design space of
 * W x H units; callers scale the cairo context.
 *
 * The layout recalls the KAT TB Plush: a small powder-coated folded
 * steel box with rounded corners and four case screws, cream silkscreen
 * and a black mini toggle (the pedal's on/off switch, used here as
 * bypass). The two knobs are our additions: LEVEL (output trim) and
 * GUITAR (source impedance). Names and branding are our own.
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <cairo.h>
#include <cmath>
#include <cstdio>

#include "BrandPath.hpp"

namespace hi_art {

constexpr double W = 240.0;
constexpr double H = 330.0;

// ---- palette ---------------------------------------------------------
struct RGB { double r, g, b; };
constexpr RGB kBodyTop    { 0.145, 0.220, 0.380 };
constexpr RGB kBodyBottom { 0.080, 0.130, 0.245 };
constexpr RGB kSeam       { 0.040, 0.075, 0.150 };
constexpr RGB kCream      { 0.945, 0.910, 0.830 };
constexpr RGB kInk        { 0.055, 0.070, 0.100 };

// ---- control layout --------------------------------------------------
enum Kind { kKnob, kToggle };

struct Control {
    int    param;      // DPF parameter index
    Kind   kind;
    double x, y;       // centre
    double r;          // hit radius (knobs)
    double w, h;       // hit box (toggles), centred on x, y
};

// parameter indices (mirrors DistrhoPluginInfo.h)
enum { P_LEVEL, P_GUITAR, P_BYPASS, P_COUNT };

// Positions are snapped so that every modgui element (centre minus half
// its film box) lands on a whole CSS pixel (1.25 design units): browsers
// place backgrounds at fractional offsets with sub-pixel blur otherwise.
// tools/render_modgui.cpp refuses to generate fractional positions.
constexpr double KNOB_R = 33.0;
constexpr double KXL = 68.75, KXR = 171.25;
constexpr double KY  = 140.0;
constexpr double LED_X = 120.0, LED_Y = 210.0;
constexpr double TOG_X = 120.0, TOG_Y = 252.5;
constexpr double TOG_W = 34.0, TOG_H = 34.0;

constexpr Control kControls[] = {
    { P_LEVEL,  kKnob,   KXL,   KY,   KNOB_R, 0, 0 },
    { P_GUITAR, kKnob,   KXR,   KY,   KNOB_R, 0, 0 },
    { P_BYPASS, kToggle, TOG_X, TOG_Y, 0, TOG_W, TOG_H },
};

struct State {
    float value[P_COUNT] = { 1.0f, 10000.0f, 0.0f };
};

// ---- helpers ---------------------------------------------------------
inline void set(cairo_t* cr, const RGB& c, double a = 1.0)
{
    cairo_set_source_rgba(cr, c.r, c.g, c.b, a);
}

inline void rounded_rect(cairo_t* cr, double x, double y, double w, double h, double r)
{
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}

enum Align { kLeft, kCenter, kRight };

// Text with its baseline at y; squeezed horizontally if wider than maxw.
inline void text(cairo_t* cr, const char* s, double x, double y, double size,
                 const RGB& c, Align align = kCenter, bool bold = true,
                 bool italic = false, const char* family = "DejaVu Sans",
                 double maxw = 0.0, double spacing = 0.0)
{
    cairo_save(cr);
    cairo_select_font_face(cr, family,
                           italic ? CAIRO_FONT_SLANT_OBLIQUE : CAIRO_FONT_SLANT_NORMAL,
                           bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    const double sx = (maxw > 0.0 && e.x_advance > maxw) ? maxw / e.x_advance : 1.0;
    const double w = e.x_advance * sx;
    double x0 = x;
    if (align == kCenter) x0 = x - w / 2;
    else if (align == kRight) x0 = x - w;
    cairo_translate(cr, x0, y);
    cairo_scale(cr, sx, 1.0);
    cairo_move_to(cr, 0, 0);
    set(cr, c);
    if (spacing > 0.0) {
        // letter-spaced capitals (cairo toy API has no tracking)
        const double adv = spacing / sx;
        for (const char* p = s; *p; ++p) {
            char b[2] = { *p, 0 };
            cairo_show_text(cr, b);
            cairo_rel_move_to(cr, adv, 0);
        }
    } else {
        cairo_show_text(cr, s);
    }
    cairo_restore(cr);
    cairo_new_path(cr);
}

// 0..1 -> angle (radians, cairo convention), 7 o'clock .. 5 o'clock
inline double knob_angle(double norm)
{
    const double deg = -150.0 + 300.0 * norm;
    return (deg - 90.0) * M_PI / 180.0;
}

inline cairo_pattern_t* body_gradient()
{
    cairo_pattern_t* g = cairo_pattern_create_linear(0, 0, 0, H);
    cairo_pattern_add_color_stop_rgb(g, 0, kBodyTop.r, kBodyTop.g, kBodyTop.b);
    cairo_pattern_add_color_stop_rgb(g, 1, kBodyBottom.r, kBodyBottom.g, kBodyBottom.b);
    return g;
}

// ---- parts -----------------------------------------------------------

// Black bakelite knob with a cream pointer, lit from top left.
inline void black_knob(cairo_t* cr, double cx, double cy, double r, double norm)
{
    const double a = knob_angle(norm);
    cairo_new_path(cr);

    // shadow
    cairo_pattern_t* sh = cairo_pattern_create_radial(cx + r * 0.1, cy + r * 0.16, r * 0.75,
                                                      cx + r * 0.1, cy + r * 0.16, r * 1.28);
    cairo_pattern_add_color_stop_rgba(sh, 0, 0, 0, 0, 0.55);
    cairo_pattern_add_color_stop_rgba(sh, 1, 0, 0, 0, 0.0);
    cairo_arc(cr, cx + r * 0.1, cy + r * 0.16, r * 1.28, 0, 2 * M_PI);
    cairo_set_source(cr, sh);
    cairo_fill(cr);
    cairo_pattern_destroy(sh);

    // knurled skirt (rotates with the knob)
    const int lobes = 14, steps = 220;
    for (int i = 0; i <= steps; ++i) {
        const double t = i * 2 * M_PI / steps;
        const double rr = r * (0.955 + 0.045 * cos(lobes * (t - a)));
        if (i == 0) cairo_move_to(cr, cx + rr * cos(t), cy + rr * sin(t));
        else        cairo_line_to(cr, cx + rr * cos(t), cy + rr * sin(t));
    }
    cairo_close_path(cr);
    cairo_pattern_t* sk = cairo_pattern_create_linear(cx - r, cy - r, cx + r, cy + r);
    cairo_pattern_add_color_stop_rgb(sk, 0, 0.20, 0.21, 0.23);
    cairo_pattern_add_color_stop_rgb(sk, 0.55, 0.10, 0.105, 0.115);
    cairo_pattern_add_color_stop_rgb(sk, 1, 0.035, 0.037, 0.042);
    cairo_set_source(cr, sk);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(sk);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.85);
    cairo_set_line_width(cr, r * 0.035);
    cairo_stroke(cr);

    // top face
    cairo_pattern_t* f = cairo_pattern_create_radial(cx - r * 0.3, cy - r * 0.35, r * 0.05,
                                                     cx, cy, r * 0.8);
    cairo_pattern_add_color_stop_rgb(f, 0, 0.235, 0.245, 0.265);
    cairo_pattern_add_color_stop_rgb(f, 0.6, 0.115, 0.12, 0.13);
    cairo_pattern_add_color_stop_rgb(f, 1, 0.045, 0.047, 0.053);
    cairo_arc(cr, cx, cy, r * 0.74, 0, 2 * M_PI);
    cairo_set_source(cr, f);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(f);
    cairo_set_source_rgba(cr, 0.45, 0.46, 0.48, 0.35);
    cairo_set_line_width(cr, r * 0.022);
    cairo_stroke(cr);

    // cream pointer line
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_width(cr, r * 0.075);
    set(cr, kCream);
    cairo_move_to(cr, cx + r * 0.10 * cos(a), cy + r * 0.10 * sin(a));
    cairo_line_to(cr, cx + r * 0.84 * cos(a), cy + r * 0.84 * sin(a));
    cairo_stroke(cr);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
}

// Miniature on/off toggle seen from above: 0 = lever up (on), 1 = down.
inline void mini_toggle(cairo_t* cr, double cx, double cy, int pos)
{
    const double rn = 8.5;
    cairo_new_path(cr);
    for (int i = 0; i < 6; ++i) {
        const double t = M_PI / 6 + i * M_PI / 3;
        if (i == 0) cairo_move_to(cr, cx + rn * cos(t), cy + rn * sin(t));
        else        cairo_line_to(cr, cx + rn * cos(t), cy + rn * sin(t));
    }
    cairo_close_path(cr);
    cairo_pattern_t* g = cairo_pattern_create_linear(cx - rn, cy - rn, cx + rn, cy + rn);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.92, 0.92, 0.90);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.35, 0.35, 0.34);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.65);
    cairo_set_line_width(cr, 0.7);
    cairo_stroke(cr);
    cairo_arc(cr, cx, cy, 5.0, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 0.16, 0.17, 0.18);
    cairo_fill(cr);

    const double dir = pos == 0 ? -1.0 : 1.0;
    const double ty = cy + dir * 13.0;
    cairo_move_to(cr, cx - 2.6 + 1.2, cy + 1.2);
    cairo_line_to(cr, cx + 2.6 + 1.2, cy + 1.2);
    cairo_line_to(cr, cx + 2.0 + 1.2, ty + 1.2);
    cairo_line_to(cr, cx - 2.0 + 1.2, ty + 1.2);
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.4);
    cairo_fill(cr);
    cairo_move_to(cr, cx - 2.6, cy);
    cairo_line_to(cr, cx + 2.6, cy);
    cairo_line_to(cr, cx + 2.0, ty);
    cairo_line_to(cr, cx - 2.0, ty);
    cairo_close_path(cr);
    cairo_pattern_t* l = cairo_pattern_create_linear(cx - 3, 0, cx + 3, 0);
    cairo_pattern_add_color_stop_rgb(l, 0, 0.28, 0.29, 0.30);
    cairo_pattern_add_color_stop_rgb(l, 0.4, 0.62, 0.63, 0.64);
    cairo_pattern_add_color_stop_rgb(l, 1, 0.22, 0.23, 0.24);
    cairo_set_source(cr, l);
    cairo_fill(cr);
    cairo_pattern_destroy(l);
    cairo_arc(cr, cx, ty, 3.4, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 0.05, 0.05, 0.055);
    cairo_fill(cr);
}

inline void led(cairo_t* cr, double cx, double cy, bool lit)
{
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, 5.0, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 0.22, 0.06, 0.04);
    cairo_fill(cr);
    if (lit) {
        cairo_pattern_t* glow = cairo_pattern_create_radial(cx, cy, 2, cx, cy, 13);
        cairo_pattern_add_color_stop_rgba(glow, 0, 1.0, 0.30, 0.16, 0.65);
        cairo_pattern_add_color_stop_rgba(glow, 1, 1.0, 0.30, 0.16, 0.0);
        cairo_arc(cr, cx, cy, 13, 0, 2 * M_PI);
        cairo_set_source(cr, glow);
        cairo_fill(cr);
    }
    cairo_pattern_t* g = cairo_pattern_create_radial(cx - 1.1, cy - 1.3, 0.5, cx, cy, 4.0);
    if (lit) {
        cairo_pattern_add_color_stop_rgb(g, 0, 1.0, 0.92, 0.86);
        cairo_pattern_add_color_stop_rgb(g, 0.4, 1.0, 0.22, 0.10);
        cairo_pattern_add_color_stop_rgb(g, 1, 0.62, 0.02, 0.02);
    } else {
        cairo_pattern_add_color_stop_rgb(g, 0, 0.55, 0.28, 0.24);
        cairo_pattern_add_color_stop_rgb(g, 1, 0.22, 0.035, 0.03);
    }
    cairo_arc(cr, cx, cy, 4.0, 0, 2 * M_PI);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
}

// Case screw: a dark countersunk head with a slot.
inline void screw(cairo_t* cr, double x, double y)
{
    cairo_pattern_t* g = cairo_pattern_create_radial(x - 1, y - 1, 0.5, x, y, 4.2);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.78, 0.78, 0.76);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.30, 0.30, 0.29);
    cairo_new_path(cr);
    cairo_arc(cr, x, y, 4.0, 0, 2 * M_PI);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.6);
    cairo_set_line_width(cr, 0.6);
    cairo_stroke(cr);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 0.10, 0.10, 0.10, 0.85);
    cairo_move_to(cr, x - 2.4, y - 0.8);
    cairo_line_to(cr, x + 2.4, y + 0.8);
    cairo_stroke(cr);
}

// Cream serif name with a hairline rule and the function line.
inline void logo(cairo_t* cr)
{
    text(cr, "HIGHNESS", W / 2, 55, 31, kCream, kCenter, true, false, "DejaVu Serif", W - 56);
    set(cr, kCream, 0.75);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, 62, 65.5);
    cairo_line_to(cr, W - 62, 65.5);
    cairo_stroke(cr);
    text(cr, "TREBLE BOOSTER", W / 2, 80, 10.5, kCream, kCenter, false, false,
         "DejaVu Sans", W - 90, 2.2);
}

// ---- layers ----------------------------------------------------------
enum Layer {
    kLayerBody  = 1 << 0,   // box, print, toggle, LED ring
    kLayerKnobs = 1 << 1,   // LEVEL / GUITAR
    kLayerToggle= 1 << 2,
    kLayerLed   = 1 << 3,
    kLayerAll   = 0xff
};

inline double norm(const State& s, int p)
{
    if (p == P_LEVEL)  return s.value[P_LEVEL] / 2.0;
    if (p == P_GUITAR) return s.value[P_GUITAR] / 20000.0;
    return 0.0;
}

inline void draw(cairo_t* cr, const State& s, unsigned layers = kLayerAll)
{
    if (layers & kLayerBody) {
        // folded steel case: gradient body, rounded corners, dark seam
        cairo_new_path(cr);
        cairo_pattern_t* g = body_gradient();
        rounded_rect(cr, 1, 1, W - 2, H - 2, 10);
        cairo_set_source(cr, g);
        cairo_fill_preserve(cr);
        cairo_pattern_destroy(g);
        cairo_set_source_rgba(cr, 0, 0, 0, 0.7);
        cairo_set_line_width(cr, 1.5);
        cairo_stroke(cr);

        // top highlight
        cairo_pattern_t* hl = cairo_pattern_create_linear(0, 0, 0, 70);
        cairo_pattern_add_color_stop_rgba(hl, 0, 1, 1, 1, 0.13);
        cairo_pattern_add_color_stop_rgba(hl, 1, 1, 1, 1, 0.0);
        rounded_rect(cr, 2, 2, W - 4, 70, 9);
        cairo_set_source(cr, hl);
        cairo_fill(cr);
        cairo_pattern_destroy(hl);

        // the folded lip around the top face, and the seam where the
        // sides fold down at the bottom
        rounded_rect(cr, 8.5, 8.5, W - 17, H - 17, 6);
        set(cr, kSeam, 0.9);
        cairo_set_line_width(cr, 1.6);
        cairo_stroke(cr);
        cairo_pattern_t* lip = cairo_pattern_create_linear(0, H - 40, 0, H);
        cairo_pattern_add_color_stop_rgba(lip, 0, 0, 0, 0, 0.0);
        cairo_pattern_add_color_stop_rgba(lip, 1, 0, 0, 0, 0.35);
        rounded_rect(cr, 1, H - 42, W - 2, 41, 9);
        cairo_set_source(cr, lip);
        cairo_fill(cr);
        cairo_pattern_destroy(lip);
        cairo_set_source_rgba(cr, 0.55, 0.62, 0.75, 0.22);
        cairo_set_line_width(cr, 1.0);
        cairo_move_to(cr, 14, H - 31);
        cairo_line_to(cr, W - 14, H - 31);
        cairo_stroke(cr);

        logo(cr);

        // control legends
        text(cr, "LEVEL",  KXL, KY + KNOB_R + 20, 13, kCream);
        text(cr, "GUITAR", KXR, KY + KNOB_R + 20, 13, kCream);
        text(cr, "OUT",    KXL, KY + KNOB_R + 32, 8.0, kCream, kCenter, false, false,
             "DejaVu Sans", 0, 1.2);
        text(cr, "SOURCE Z", KXR, KY + KNOB_R + 32, 7.5, kCream, kCenter, false, false,
             "DejaVu Sans", 0, 0.8);

        text(cr, "BYPASS", TOG_X, TOG_Y + 30, 9.0, kCream, kCenter, false, false,
             "DejaVu Sans", 0, 1.4);

        // case screws in the four corners
        screw(cr, 16, 16);
        screw(cr, W - 16, 16);
        screw(cr, 16, H - 16);
        screw(cr, W - 16, H - 16);

        // maker wordmark, baked from Bitcount Grid Double (tools/gen_brand.py)
        set(cr, kCream, 0.92);
        hi_brand::draw(cr, W / 2, H - 13, 12.0);
    }

    if (layers & kLayerKnobs) {
        black_knob(cr, KXL, KY, KNOB_R, norm(s, P_LEVEL));
        black_knob(cr, KXR, KY, KNOB_R, norm(s, P_GUITAR));
    }
    if (layers & kLayerToggle)
        mini_toggle(cr, TOG_X, TOG_Y, s.value[P_BYPASS] > 0.5f ? 1 : 0);
    if (layers & kLayerLed)
        led(cr, LED_X, LED_Y, s.value[P_BYPASS] < 0.5f);
}

} // namespace hi_art
