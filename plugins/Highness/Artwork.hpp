/*
 * Highness - pedal artwork, drawn with cairo.
 *
 * Shared by the scalable plugin UI (UIHighness.cpp) and by the modgui
 * renderer (tools/render_modgui.cpp), so the desktop GUI and the modgui
 * look the same. Everything is drawn in a fixed design space of W x H
 * units; callers scale the cairo context.
 *
 * "The Crowned Peak": the face is a full-bleed night scene. An aurora
 * burns over a dark massif, a golden crown rests on the summit, and the
 * snowfield below carries two granite erratics with the LEVEL and GUITAR
 * knobs set into them; the case toggle sits on a flat stone. The CHECK
 * lamp is the crown's centre jewel. Names and branding are our own.
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <cairo.h>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "BrandPath.hpp"

namespace hi_art {

constexpr double W = 240.0;
constexpr double H = 330.0;

// ---- palette ---------------------------------------------------------
struct RGB { double r, g, b; };
constexpr RGB kCream     { 0.950, 0.925, 0.850 };
constexpr RGB kInk       { 0.055, 0.070, 0.100 };
constexpr RGB kSnowInk   { 0.180, 0.260, 0.340 };
constexpr RGB kGold      { 0.850, 0.620, 0.200 };
constexpr RGB kGoldLight { 1.000, 0.860, 0.470 };
constexpr RGB kGoldDark  { 0.430, 0.260, 0.055 };
constexpr RGB kRock      { 0.095, 0.125, 0.190 };
constexpr RGB kRockLit   { 0.200, 0.270, 0.380 };
constexpr RGB kSnow      { 0.900, 0.950, 0.995 };
constexpr RGB kSnowShade { 0.640, 0.760, 0.880 };
constexpr RGB kSkyTop    { 0.028, 0.055, 0.130 };
constexpr RGB kSkyBottom { 0.075, 0.180, 0.250 };
constexpr RGB kAuroraA   { 0.350, 0.950, 0.650 };
constexpr RGB kAuroraB   { 0.640, 0.440, 0.950 };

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
constexpr double KNOB_R = 30.0;
constexpr double KXL = 60.0, KXR = 180.0;
constexpr double KY  = 228.75;
constexpr double LED_X = 120.0, LED_Y = 147.5;
constexpr double TOG_X = 120.0, TOG_Y = 280.0;
constexpr double TOG_W = 34.0, TOG_H = 34.0;
constexpr double BOULDER_R = 38.0;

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

inline void ellipse(cairo_t* cr, double x, double y, double rx, double ry)
{
    cairo_save(cr);
    cairo_translate(cr, x, y);
    cairo_scale(cr, rx, ry);
    cairo_arc(cr, 0, 0, 1, 0, 2 * M_PI);
    cairo_restore(cr);
}

enum Align { kLeft, kCenter, kRight };

inline void text(cairo_t* cr, const char* s, double x, double y, double size,
                 const RGB& c, Align align = kCenter, bool bold = true,
                 bool italic = false, const char* family = "DejaVu Sans",
                 double maxw = 0.0, double spacing = 0.0)
{
    cairo_save(cr);
    cairo_select_font_face(cr, family,
                           italic ? CAIRO_FONT_SLANT_ITALIC : CAIRO_FONT_SLANT_NORMAL,
                           bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    double sx = 1.0;
    if (maxw > 0.0 && e.x_advance > maxw)
        sx = maxw / e.x_advance;
    const double w = e.x_advance * sx + spacing * (strlen(s) - 1);
    double x0 = x;
    if (align == kCenter) x0 = x - w / 2;
    else if (align == kRight) x0 = x - w;
    cairo_translate(cr, x0, y);
    cairo_scale(cr, sx, 1.0);
    set(cr, c);
    double cx = 0;
    for (const char* p = s; *p; ++p) {
        char b[2] = { *p, 0 };
        cairo_text_extents(cr, b, &e);
        cairo_move_to(cr, cx, 0);
        cairo_show_text(cr, b);
        cx += e.x_advance + spacing;
    }
    cairo_restore(cr);
    cairo_new_path(cr);
}

inline double knob_angle(double norm)
{
    const double deg = -150.0 + 300.0 * norm;
    return (deg - 90.0) * M_PI / 180.0;
}

// ---- parts -----------------------------------------------------------
inline void black_knob(cairo_t* cr, double cx, double cy, double r, double norm)
{
    const double a = knob_angle(norm);
    cairo_new_path(cr);

    // shadow
    cairo_pattern_t* sh = cairo_pattern_create_radial(cx + r * 0.1, cy + r * 0.16, r * 0.75,
                                                      cx + r * 0.1, cy + r * 0.16, r * 1.28);
    cairo_pattern_add_color_stop_rgba(sh, 0, 0, 0, 0, 0.50);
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
    cairo_set_source(cr, f);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(f);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.7);
    cairo_set_line_width(cr, r * 0.03);
    cairo_stroke(cr);

    // cream pointer
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_width(cr, r * 0.11);
    set(cr, kCream);
    cairo_move_to(cr, cx + r * 0.18 * cos(a), cy + r * 0.18 * sin(a));
    cairo_line_to(cr, cx + r * 0.82 * cos(a), cy + r * 0.82 * sin(a));
    cairo_stroke(cr);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
    cairo_new_path(cr);
}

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
    cairo_new_path(cr);
}

inline void led(cairo_t* cr, double cx, double cy, bool lit)
{
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, 5.0, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 0.20, 0.13, 0.05);
    cairo_fill(cr);
    if (lit) {
        cairo_pattern_t* glow = cairo_pattern_create_radial(cx, cy, 2, cx, cy, 13);
        cairo_pattern_add_color_stop_rgba(glow, 0, 1.0, 0.78, 0.32, 0.70);
        cairo_pattern_add_color_stop_rgba(glow, 1, 1.0, 0.78, 0.32, 0.0);
        cairo_arc(cr, cx, cy, 13, 0, 2 * M_PI);
        cairo_set_source(cr, glow);
        cairo_fill(cr);
    }
    cairo_pattern_t* g = cairo_pattern_create_radial(cx - 1.1, cy - 1.3, 0.5, cx, cy, 4.0);
    if (lit) {
        cairo_pattern_add_color_stop_rgb(g, 0, 1.0, 0.98, 0.86);
        cairo_pattern_add_color_stop_rgb(g, 0.4, 1.0, 0.74, 0.22);
        cairo_pattern_add_color_stop_rgb(g, 1, 0.58, 0.24, 0.02);
    } else {
        cairo_pattern_add_color_stop_rgb(g, 0, 0.52, 0.40, 0.22);
        cairo_pattern_add_color_stop_rgb(g, 1, 0.20, 0.13, 0.05);
    }
    cairo_arc(cr, cx, cy, 4.0, 0, 2 * M_PI);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
}

// A granite erratic: an irregular cool-grey stone with a snow cap; the
// knob is mounted in its face.
inline void boulder(cairo_t* cr, double x, double y, double r)
{
    cairo_new_path(cr);
    const int N = 48;
    for (int i = 0; i <= N; ++i) {
        const double a = 2 * M_PI * i / N;
        const double rr = r * (1.0 + 0.035 * std::sin(a * 5 + x * 0.07)
                                   + 0.018 * std::sin(a * 9 + y * 0.05));
        const double px = x + std::cos(a) * rr, py = y + std::sin(a) * rr;
        if (i == 0) cairo_move_to(cr, px, py); else cairo_line_to(cr, px, py);
    }
    cairo_close_path(cr);
    cairo_pattern_t* g = cairo_pattern_create_radial(x - r * 0.3, y - r * 0.4,
                                                     r * 0.1, x, y, r * 1.05);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.72, 0.76, 0.80);
    cairo_pattern_add_color_stop_rgb(g, 0.6, 0.54, 0.60, 0.66);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.34, 0.40, 0.47);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    set(cr, { 0.14, 0.18, 0.24 }, 0.8);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    // snow settled on the upper rim
    cairo_new_path(cr);
    cairo_arc(cr, x, y, r * 0.93, M_PI * 1.12, M_PI * 1.88);
    cairo_arc_negative(cr, x, y, r * 0.72, M_PI * 1.88, M_PI * 1.12);
    cairo_close_path(cr);
    set(cr, kSnow, 0.75);
    cairo_fill(cr);

    // cracks
    cairo_set_line_width(cr, 0.8);
    set(cr, { 0.16, 0.20, 0.26 }, 0.45);
    cairo_new_path(cr);
    cairo_move_to(cr, x - r * 0.62, y - r * 0.18);
    cairo_line_to(cr, x - r * 0.28, y - r * 0.02);
    cairo_line_to(cr, x - r * 0.34, y + r * 0.30);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, x + r * 0.55, y + r * 0.42);
    cairo_line_to(cr, x + r * 0.30, y + r * 0.18);
    cairo_stroke(cr);
    cairo_new_path(cr);
}

inline void ticks(cairo_t* cr, double cx, double cy, double r)
{
    for (int i = 0; i <= 10; ++i) {
        const double a = knob_angle(i / 10.0);
        cairo_set_line_width(cr, 0.9);
        set(cr, { 0.18, 0.23, 0.30 }, i == 5 ? 0.85 : 0.45);
        cairo_new_path(cr);
        cairo_move_to(cr, cx + (r + 4.0) * cos(a), cy + (r + 4.0) * sin(a));
        cairo_line_to(cr, cx + (r + 6.5) * cos(a), cy + (r + 6.5) * sin(a));
        cairo_stroke(cr);
    }
    cairo_new_path(cr);
}

// ---- the scene -------------------------------------------------------
inline void aurora_curtain(cairo_t* cr, double x, double wdt, const RGB& c,
                           double phase, double alpha)
{
    cairo_new_path(cr);
    const int N = 18;
    for (int i = 0; i <= N; ++i) {
        const double t = i / double(N);
        const double y = 206 * t;
        const double xx = x + std::sin(t * 6.0 + phase) * 9 + t * 12;
        if (i == 0) cairo_move_to(cr, xx, y); else cairo_line_to(cr, xx, y);
    }
    for (int i = N; i >= 0; --i) {
        const double t = i / double(N);
        const double y = 206 * t;
        const double xx = x + wdt + std::sin(t * 5.0 + phase + 1.2) * 8 + t * 12;
        cairo_line_to(cr, xx, y);
    }
    cairo_close_path(cr);
    cairo_pattern_t* g = cairo_pattern_create_linear(0, 0, 0, 206);
    cairo_pattern_add_color_stop_rgba(g, 0.0, c.r, c.g, c.b, 0.05);
    cairo_pattern_add_color_stop_rgba(g, 0.45, c.r, c.g, c.b, alpha);
    cairo_pattern_add_color_stop_rgba(g, 1.0, c.r, c.g, c.b, 0.0);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
    cairo_new_path(cr);
}

inline void star(cairo_t* cr, double x, double y, double r, double a)
{
    cairo_new_path(cr);
    cairo_arc(cr, x, y, r, 0, 2 * M_PI);
    set(cr, { 1.0, 0.98, 0.90 }, a);
    cairo_fill(cr);
    cairo_new_path(cr);
}

inline void crown(cairo_t* cr)
{
    const double cx = 120.0, base = 152.0;
    // gold setting behind the centre jewel
    cairo_new_path(cr);
    cairo_arc(cr, cx, LED_Y, 10.5, 0, 2 * M_PI);
    set(cr, kGoldDark, 0.9);
    cairo_fill(cr);
    cairo_new_path(cr);
    cairo_arc(cr, cx, LED_Y, 10.5, 0, 2 * M_PI);
    set(cr, kGoldLight, 0.55);
    cairo_set_line_width(cr, 0.8);
    cairo_stroke(cr);

    // band
    cairo_new_path(cr);
    cairo_move_to(cr, cx - 23, base - 9);
    cairo_line_to(cr, cx + 23, base - 9);
    cairo_line_to(cr, cx + 21, base);
    cairo_line_to(cr, cx - 21, base);
    cairo_close_path(cr);
    cairo_pattern_t* bg = cairo_pattern_create_linear(cx - 23, 0, cx + 23, 0);
    cairo_pattern_add_color_stop_rgb(bg, 0, kGoldDark.r, kGoldDark.g, kGoldDark.b);
    cairo_pattern_add_color_stop_rgb(bg, 0.45, kGold.r, kGold.g, kGold.b);
    cairo_pattern_add_color_stop_rgb(bg, 0.7, kGoldLight.r, kGoldLight.g, kGoldLight.b);
    cairo_pattern_add_color_stop_rgb(bg, 1, kGoldDark.r, kGoldDark.g, kGoldDark.b);
    cairo_set_source(cr, bg);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(bg);
    set(cr, kGoldDark, 0.9);
    cairo_set_line_width(cr, 0.7);
    cairo_stroke(cr);

    // five points
    const double tipx[5] = { cx - 22, cx - 11, cx, cx + 11, cx + 22 };
    const double tipy[5] = { base - 24, base - 30, base - 34, base - 30, base - 24 };
    for (int i = 0; i < 5; ++i) {
        cairo_new_path(cr);
        cairo_move_to(cr, tipx[i] - 5.5, base - 9);
        cairo_line_to(cr, tipx[i], tipy[i]);
        cairo_line_to(cr, tipx[i] + 5.5, base - 9);
        cairo_close_path(cr);
        cairo_pattern_t* pg = cairo_pattern_create_linear(tipx[i] - 5, 0, tipx[i] + 5, 0);
        cairo_pattern_add_color_stop_rgb(pg, 0, kGoldDark.r, kGoldDark.g, kGoldDark.b);
        cairo_pattern_add_color_stop_rgb(pg, 0.5, kGoldLight.r, kGoldLight.g, kGoldLight.b);
        cairo_pattern_add_color_stop_rgb(pg, 1, kGoldDark.r, kGoldDark.g, kGoldDark.b);
        cairo_set_source(cr, pg);
        cairo_fill_preserve(cr);
        cairo_pattern_destroy(pg);
        set(cr, kGoldDark, 0.85);
        cairo_set_line_width(cr, 0.6);
        cairo_stroke(cr);
        // ball on the tip
        cairo_new_path(cr);
        cairo_arc(cr, tipx[i], tipy[i] - 2.4, 2.4, 0, 2 * M_PI);
        cairo_pattern_t* ball = cairo_pattern_create_radial(tipx[i] - 0.8,
                                                           tipy[i] - 3.2, 0.3,
                                                           tipx[i], tipy[i] - 2.4, 2.6);
        cairo_pattern_add_color_stop_rgb(ball, 0, kGoldLight.r, kGoldLight.g, kGoldLight.b);
        cairo_pattern_add_color_stop_rgb(ball, 1, kGoldDark.r, kGoldDark.g, kGoldDark.b);
        cairo_set_source(cr, ball);
        cairo_fill(cr);
        cairo_pattern_destroy(ball);
    }
    // small jewels either side of the centre
    for (int d = -1; d <= 1; d += 2) {
        cairo_new_path(cr);
        cairo_arc(cr, cx + d * 15.0, base - 4.5, 1.8, 0, 2 * M_PI);
        set(cr, { 0.35, 0.85, 0.90 }, 0.9);
        cairo_fill(cr);
    }
    cairo_new_path(cr);
}

inline void scene(cairo_t* cr)
{
    // sky
    cairo_new_path(cr);
    cairo_rectangle(cr, 0, 0, W, 210);
    cairo_pattern_t* sky = cairo_pattern_create_linear(0, 0, 0, 210);
    cairo_pattern_add_color_stop_rgb(sky, 0, kSkyTop.r, kSkyTop.g, kSkyTop.b);
    cairo_pattern_add_color_stop_rgb(sky, 1, kSkyBottom.r, kSkyBottom.g, kSkyBottom.b);
    cairo_set_source(cr, sky);
    cairo_fill(cr);
    cairo_pattern_destroy(sky);

    // aurora
    aurora_curtain(cr, 18, 30, kAuroraA, 0.4, 0.20);
    aurora_curtain(cr, 62, 24, kAuroraB, 2.0, 0.16);
    aurora_curtain(cr, 104, 34, kAuroraA, 4.1, 0.22);
    aurora_curtain(cr, 158, 26, kAuroraB, 1.1, 0.15);
    aurora_curtain(cr, 196, 30, kAuroraA, 3.2, 0.18);

    // stars
    unsigned seed = 20261204u;
    for (int i = 0; i < 60; ++i) {
        seed = seed * 1103515245u + 12345u;
        const double x = ((seed >> 8) % 1000) / 1000.0 * W;
        seed = seed * 1103515245u + 12345u;
        const double y = ((seed >> 8) % 1000) / 1000.0 * 175;
        seed = seed * 1103515245u + 12345u;
        const double r = 0.4 + ((seed >> 8) % 100) / 100.0 * 1.1;
        const double a = 0.20 + ((seed >> 20) % 100) / 100.0 * 0.55;
        star(cr, x, y, r, a);
    }

    // glow behind the crown
    cairo_new_path(cr);
    cairo_rectangle(cr, 0, 80, W, 90);
    cairo_pattern_t* glow = cairo_pattern_create_radial(120, 118, 6, 120, 118, 70);
    cairo_pattern_add_color_stop_rgba(glow, 0, 1.0, 0.80, 0.35, 0.28);
    cairo_pattern_add_color_stop_rgba(glow, 1, 1.0, 0.80, 0.35, 0.0);
    cairo_set_source(cr, glow);
    cairo_fill(cr);
    cairo_pattern_destroy(glow);

    // massif: back range, main peak, side peaks
    cairo_new_path(cr);
    cairo_move_to(cr, 0, 205);
    cairo_line_to(cr, 24, 178);
    cairo_line_to(cr, 44, 190);
    cairo_line_to(cr, 62, 164);
    cairo_line_to(cr, 84, 186);
    cairo_line_to(cr, 104, 170);
    cairo_line_to(cr, 120, 158);
    cairo_line_to(cr, 138, 172);
    cairo_line_to(cr, 160, 160);
    cairo_line_to(cr, 180, 188);
    cairo_line_to(cr, 200, 168);
    cairo_line_to(cr, 220, 190);
    cairo_line_to(cr, 240, 176);
    cairo_line_to(cr, 240, 230);
    cairo_line_to(cr, 0, 230);
    cairo_close_path(cr);
    set(cr, { 0.075, 0.100, 0.155 }, 0.95);
    cairo_fill(cr);

    // main peak
    cairo_new_path(cr);
    cairo_move_to(cr, 8, 246);
    cairo_line_to(cr, 28, 224);
    cairo_line_to(cr, 48, 204);
    cairo_line_to(cr, 70, 188);
    cairo_line_to(cr, 92, 172);
    cairo_line_to(cr, 108, 160);
    cairo_line_to(cr, 120, 152);
    cairo_line_to(cr, 134, 162);
    cairo_line_to(cr, 150, 174);
    cairo_line_to(cr, 172, 190);
    cairo_line_to(cr, 196, 208);
    cairo_line_to(cr, 218, 226);
    cairo_line_to(cr, 234, 246);
    cairo_line_to(cr, 234, 274);
    cairo_line_to(cr, 8, 274);
    cairo_close_path(cr);
    set(cr, kRock);
    cairo_fill(cr);

    // snow on the upper faces, with a jagged snowline
    cairo_new_path(cr);
    cairo_move_to(cr, 92, 172);
    cairo_line_to(cr, 108, 160);
    cairo_line_to(cr, 120, 152);
    cairo_line_to(cr, 134, 162);
    cairo_line_to(cr, 150, 174);
    cairo_line_to(cr, 154, 186);
    cairo_line_to(cr, 146, 182);
    cairo_line_to(cr, 140, 196);
    cairo_line_to(cr, 133, 184);
    cairo_line_to(cr, 126, 200);
    cairo_line_to(cr, 120, 186);
    cairo_line_to(cr, 113, 202);
    cairo_line_to(cr, 106, 188);
    cairo_line_to(cr, 99, 196);
    cairo_line_to(cr, 94, 184);
    cairo_close_path(cr);
    set(cr, kSnow, 0.96);
    cairo_fill(cr);

    // a shaded face on the left of the summit
    cairo_new_path(cr);
    cairo_move_to(cr, 70, 188);
    cairo_line_to(cr, 92, 172);
    cairo_line_to(cr, 86, 200);
    cairo_line_to(cr, 78, 208);
    cairo_close_path(cr);
    set(cr, kSnowShade, 0.75);
    cairo_fill(cr);

    // right shoulder snow
    cairo_new_path(cr);
    cairo_move_to(cr, 150, 174);
    cairo_line_to(cr, 172, 190);
    cairo_line_to(cr, 164, 196);
    cairo_line_to(cr, 158, 188);
    cairo_line_to(cr, 152, 192);
    cairo_close_path(cr);
    set(cr, kSnowShade, 0.6);
    cairo_fill(cr);

    // ridge lines
    cairo_set_line_width(cr, 0.8);
    set(cr, kRockLit, 0.35);
    cairo_new_path(cr);
    cairo_move_to(cr, 120, 152);
    cairo_line_to(cr, 112, 186);
    cairo_line_to(cr, 118, 214);
    cairo_move_to(cr, 120, 152);
    cairo_line_to(cr, 131, 184);
    cairo_line_to(cr, 128, 216);
    cairo_stroke(cr);

    // the crown on the summit
    crown(cr);

    // snowfield
    cairo_new_path(cr);
    cairo_move_to(cr, 0, 218);
    for (int i = 0; i <= 16; ++i) {
        const double x = W * i / 16;
        cairo_line_to(cr, x, 212 + 6.0 * std::sin(i * 1.2) + 3.0 * std::sin(i * 0.5));
    }
    cairo_line_to(cr, W, H);
    cairo_line_to(cr, 0, H);
    cairo_close_path(cr);
    cairo_pattern_t* sf = cairo_pattern_create_linear(0, 210, 0, H);
    cairo_pattern_add_color_stop_rgb(sf, 0, 0.94, 0.97, 1.0);
    cairo_pattern_add_color_stop_rgb(sf, 0.45, 0.80, 0.88, 0.95);
    cairo_pattern_add_color_stop_rgb(sf, 1, 0.62, 0.73, 0.84);
    cairo_set_source(cr, sf);
    cairo_fill(cr);
    cairo_pattern_destroy(sf);

    // drifts
    for (int i = 0; i < 5; ++i) {
        cairo_new_path(cr);
        for (int k = 0; k <= 20; ++k) {
            const double x = W * k / 20;
            const double y = 224 + i * 22 + 3.0 * std::sin(k * 0.8 + i);
            if (k == 0) cairo_move_to(cr, x, y); else cairo_line_to(cr, x, y);
        }
        set(cr, { 0.55, 0.68, 0.80 }, 0.35);
        cairo_set_line_width(cr, 0.9);
        cairo_stroke(cr);
    }
    // sparkle
    seed = 777u;
    for (int i = 0; i < 40; ++i) {
        seed = seed * 1103515245u + 12345u;
        const double x = ((seed >> 8) % 1000) / 1000.0 * W;
        seed = seed * 1103515245u + 12345u;
        const double y = 200 + ((seed >> 8) % 1000) / 1000.0 * 125;
        star(cr, x, y, 0.5, 0.35);
    }
    // a crevasse at the lower left
    cairo_new_path(cr);
    cairo_move_to(cr, 10, 304);
    cairo_curve_to(cr, 26, 300, 40, 308, 56, 303);
    cairo_curve_to(cr, 46, 309, 28, 312, 10, 309);
    cairo_close_path(cr);
    set(cr, { 0.28, 0.39, 0.51 }, 0.75);
    cairo_fill(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, 10, 309);
    cairo_curve_to(cr, 28, 312, 46, 309, 56, 303);
    set(cr, { 0.90, 0.96, 1.0 }, 0.55);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    // contact shadows, then the two boulders and the toggle stone
    for (int i = 0; i < 2; ++i) {
        cairo_new_path(cr);
        ellipse(cr, i ? KXR : KXL, KY + BOULDER_R * 0.72,
                BOULDER_R * 0.92, 7.5);
        set(cr, { 0.34, 0.46, 0.58 }, 0.45);
        cairo_fill(cr);
    }
    cairo_new_path(cr);
    ellipse(cr, TOG_X, 298.0, 20.0, 5.5);
    set(cr, { 0.34, 0.46, 0.58 }, 0.40);
    cairo_fill(cr);
    boulder(cr, KXL, KY, BOULDER_R);
    boulder(cr, KXR, KY, BOULDER_R);
    boulder(cr, TOG_X, 290.0, 17.0);
}

// ---- enclosure -------------------------------------------------------
inline void body(cairo_t* cr)
{
    // the scene is the face: clip it to the enclosure
    cairo_new_path(cr);
    rounded_rect(cr, 0, 0, W, H, 10);
    set(cr, { 0.03, 0.04, 0.06 });
    cairo_fill(cr);
    cairo_save(cr);
    rounded_rect(cr, 1.2, 1.2, W - 2.4, H - 2.4, 9);
    cairo_clip(cr);
    scene(cr);
    cairo_restore(cr);
    cairo_new_path(cr);
    rounded_rect(cr, 1.2, 1.2, W - 2.4, H - 2.4, 9);
    set(cr, kCream, 0.28);
    cairo_set_line_width(cr, 0.8);
    cairo_stroke(cr);

    // title in the aurora
    text(cr, "HIGHNESS", W / 2 + 1.0, 39.0, 27, { 0.02, 0.03, 0.06 },
         kCenter, true, false, "DejaVu Serif", W - 30);
    text(cr, "HIGHNESS", W / 2, 38.0, 27, kCream,
         kCenter, true, false, "DejaVu Serif", W - 30);
    text(cr, "TREBLE BOOSTER", W / 2, 52.0, 8.0, kCream,
         kCenter, false, false, "DejaVu Sans", W - 70, 2.4);

    // knob ticks and legends on the boulders / snow
    ticks(cr, KXL, KY, KNOB_R);
    ticks(cr, KXR, KY, KNOB_R);
    text(cr, "LEVEL", KXL, 184.0, 9.5, kCream, kCenter, true,
         false, "DejaVu Sans Condensed", 60.0, 1.2);
    text(cr, "GUITAR", KXR, 184.0, 9.5, kCream, kCenter, true,
         false, "DejaVu Sans Condensed", 70.0, 1.2);

    text(cr, "BYPASS", TOG_X, 258.0, 8.0, kSnowInk, kCenter, false,
         false, "DejaVu Sans", 60.0, 1.6);

    // maker line
    set(cr, kSnowInk, 0.75);
    hi_brand::draw(cr, W / 2, H - 11, 11.0);
}

// ---- layers ----------------------------------------------------------
enum Layer {
    kLayerBody   = 1 << 0,
    kLayerKnobs  = 1 << 1,
    kLayerToggle = 1 << 2,
    kLayerLed    = 1 << 3,
    kLayerAll    = 0xff
};

inline double norm(const State& s, int p)
{
    if (p == P_LEVEL)  return s.value[P_LEVEL] / 2.0;
    if (p == P_GUITAR) return s.value[P_GUITAR] / 20000.0;
    return 0.0;
}

inline void draw(cairo_t* cr, const State& s, unsigned layers = kLayerAll)
{
    if (layers & kLayerBody)
        body(cr);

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
