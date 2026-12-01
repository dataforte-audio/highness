/*
 * Renders the modgui for Highness from the same cairo artwork as the
 * plugin UI (plugins/Highness/Artwork.hpp).
 *
 *   render_modgui <outdir>            modgui images, icon.html, stylesheet.css
 *                                     and modgui.ttl (positions come from the
 *                                     artwork's control layout)
 *   render_modgui --preview <file> [scale [v0 v1 ...]]
 *                                     full pedal; optional parameter values
 *                                     in parameter order (default: defaults)
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "../plugins/Highness/Artwork.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

using namespace hi_art;

// modgui CSS size of the pedal = design size * CSS_SCALE; images are
// rendered at IMG_SCALE times that for high-DPI screens.
static constexpr double CSS_SCALE = 0.8;
static constexpr double IMG_SCALE = 2.0;
static constexpr int KNOB_FRAMES = 61;

// Film-strip boxes in design units, chosen so frames are whole pixels at
// both CSS scale (x0.8) and image scale (x1.6): mod-ui derives the frame
// count from the strip width.
static constexpr double KNOB_BOX = 90.0;
static constexpr double LED_BOX = 30.0;

static bool g_fractional = false;

static std::string px(double design)
{
    const double v = design * CSS_SCALE;
    if (std::fabs(v - std::round(v)) > 1e-6) {
        std::fprintf(stderr, "error: CSS value %g px is not a whole pixel\n", v);
        g_fractional = true;
    }
    char b[32];
    std::snprintf(b, sizeof b, "%gpx", v);
    return b;
}

// absolutely positioned box of `box` design units centred on (x, y)
static std::string place(double x, double y, double box)
{
    return "left: " + px(x - box / 2) + "; top: " + px(y - box / 2) +
           "; width: " + px(box) + "; height: " + px(box) + ";";
}

static std::string film(const char* img, int frames, double box)
{
    return std::string("background-image: url(/resources/") + img +
           "{{{ns}}}); background-repeat: no-repeat; background-size: " +
           px(box * frames) + " " + px(box) + ";";
}

static bool save(cairo_surface_t* s, const std::string& path)
{
    if (cairo_surface_write_to_png(s, path.c_str()) != CAIRO_STATUS_SUCCESS) {
        std::fprintf(stderr, "cannot write %s\n", path.c_str());
        return false;
    }
    std::printf("wrote %s (%dx%d)\n", path.c_str(),
                cairo_image_surface_get_width(s), cairo_image_surface_get_height(s));
    return true;
}

static bool write_text(const std::string& path, const std::string& body)
{
    std::ofstream f(path);
    f << body;
    std::printf("wrote %s\n", path.c_str());
    return bool(f);
}

static cairo_surface_t* surface(double w, double h, double scale, cairo_t** cr)
{
    cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
                                                    (int)std::lround(w * scale),
                                                    (int)std::lround(h * scale));
    *cr = cairo_create(s);
    cairo_scale(*cr, scale, scale);
    return s;
}

static bool pedal(const std::string& path, unsigned layers, double scale, const State& st = State())
{
    cairo_t* cr;
    cairo_surface_t* s = surface(W, H, scale, &cr);
    draw(cr, st, layers);
    cairo_destroy(cr);
    const bool ok = save(s, path);
    cairo_surface_destroy(s);
    return ok;
}

// Horizontal film strip: frame i draws `fn(cr, i)` centred in a box.
template <typename F>
static bool strip(const std::string& path, int frames, double box, double scale, F fn)
{
    cairo_t* cr;
    cairo_surface_t* s = surface(box * frames, box, scale, &cr);
    for (int i = 0; i < frames; ++i) {
        cairo_save(cr);
        cairo_translate(cr, i * box + box / 2, box / 2);
        fn(cr, i);
        cairo_restore(cr);
    }
    cairo_destroy(cr);
    const bool ok = save(s, path);
    cairo_surface_destroy(s);
    return ok;
}

static const char* kJacks = R"(    <div class="mod-pedal-input">
        {{#effect.ports.audio.input}}
        <div class="mod-input mod-input-disconnected" title="{{name}}" mod-role="input-audio-port" mod-port-symbol="{{symbol}}">
            <div class="mod-pedal-input-image"></div>
        </div>
        {{/effect.ports.audio.input}}
    </div>
    <div class="mod-pedal-output">
        {{#effect.ports.audio.output}}
        <div class="mod-output mod-output-disconnected" title="{{name}}" mod-role="output-audio-port" mod-port-symbol="{{symbol}}">
            <div class="mod-pedal-output-image"></div>
        </div>
        {{/effect.ports.audio.output}}
    </div>
)";

static bool write_modgui_text(const std::string& dir)
{
    std::string html =
        "<div class=\"mod-pedal hi-pedal\">\n"
        "    <div mod-role=\"drag-handle\" class=\"mod-drag-handle\"></div>\n"
        "    <div class=\"hi-knob hi-level\" mod-role=\"input-control-port\" mod-port-symbol=\"level\" mod-widget=\"film\"></div>\n"
        "    <div class=\"hi-knob hi-guitar\" mod-role=\"input-control-port\" mod-port-symbol=\"guitar\" mod-widget=\"film\"></div>\n"
        "    <div class=\"hi-led mod-light\" mod-role=\"bypass-light\"></div>\n"
        "    <div class=\"hi-bypass\" mod-role=\"bypass\"></div>\n";
    html += kJacks;
    html += "</div>\n";

    std::string css = "/* generated by tools/render_modgui.cpp from Artwork.hpp -- do not edit */\n";
    css += ".hi-pedal { position: relative; width: " + px(W) + "; height: " + px(H) +
           "; background-image: url(/resources/pedal.png{{{ns}}}); background-size: " +
           px(W) + " " + px(H) + "; background-repeat: no-repeat; }\n";
    // z-index: mod-ui lays an invisible .mod-drag-handle over the whole pedal
    // with z-index 20 (html/css/pedals.css), so a control without a z-index
    // never receives clicks or wheel events - only the footswitch, which mod-ui
    // gives z-index 20 and a later place in the DOM. 30 puts ours above it.
    css += ".hi-pedal .hi-knob, .hi-pedal .hi-led, .hi-pedal .hi-bypass { position: absolute; cursor: pointer; z-index: 30; }\n";
    css += ".hi-pedal .hi-level { " + place(KXL, KY, KNOB_BOX) + " " +
           film("knob.png", KNOB_FRAMES, KNOB_BOX) + " }\n";
    css += ".hi-pedal .hi-guitar { " + place(KXR, KY, KNOB_BOX) + " " +
           film("knob.png", KNOB_FRAMES, KNOB_BOX) + " }\n";
    css += ".mod-pedal.hi-pedal .hi-led { " + place(LED_X, LED_Y, LED_BOX) + " " +
           film("led.png", 2, LED_BOX) + " background-position: 0px 0px; }\n";
    // the bypass light: mod-ui styles every .mod-light.on/.off with its own
    // 32x32 red-light images (.mod-pedal .mod-light.on/.off in pedals.css),
    // which would replace our 2-frame strip and stretch/crop it. Out-specify it.
    css += ".mod-pedal.hi-pedal .hi-led.off { background-position: 0px 0px; }\n";
    css += ".mod-pedal.hi-pedal .hi-led.on { background-position: -" + px(LED_BOX) + " 0px; }\n";
    css += ".hi-pedal .hi-bypass { " + place(TOG_X, TOG_Y, 40.0) +
           " border-radius: 50%; cursor: pointer; }\n";
    css += ".hi-pedal .mod-pedal-input, .hi-pedal .mod-pedal-output { top: " + px(222.5) + "; }\n";

    const std::string ttl =
        "@prefix modgui: <http://moddevices.com/ns/modgui#> .\n"
        "@prefix lv2:    <http://lv2plug.in/ns/lv2core#> .\n\n"
        "<http://dataforte.net/plugins/highness>\n"
        "    modgui:gui [\n"
        "        modgui:resourcesDirectory <modgui> ;\n"
        "        modgui:iconTemplate <modgui/icon.html> ;\n"
        "        modgui:stylesheet <modgui/stylesheet.css> ;\n"
        "        modgui:screenshot <modgui/screenshot.png> ;\n"
        "        modgui:thumbnail <modgui/thumbnail.png> ;\n"
        "        modgui:brand \"Dataforte\" ;\n"
        "        modgui:label \"Highness\" ;\n"
        "    ] .\n";

    return write_text(dir + "/icon.html", html) &&
           write_text(dir + "/stylesheet.css", css) &&
           write_text(dir + "/modgui.ttl", ttl);
}

int main(int argc, char** argv)
{
    if (argc >= 3 && std::string(argv[1]) == "--preview") {
        const double scale = argc >= 4 ? std::atof(argv[3]) : 1.0;
        State st;
        for (int i = 4; i < argc && i - 4 < P_COUNT; ++i)
            st.value[i - 4] = static_cast<float>(std::atof(argv[i]));
        return pedal(argv[2], kLayerAll, scale, st) ? 0 : 1;
    }
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <outdir> | --preview <file.png> [scale [values...]]\n", argv[0]);
        return 1;
    }
    const std::string dir = argv[1];
    const double sc = CSS_SCALE * IMG_SCALE;   // design units -> image pixels
    bool ok = true;

    ok &= pedal(dir + "/pedal.png", kLayerBody | kLayerToggle, sc);
    ok &= strip(dir + "/knob.png", KNOB_FRAMES, KNOB_BOX, sc, [](cairo_t* cr, int i) {
        black_knob(cr, 0, 0, KNOB_R, i / double(KNOB_FRAMES - 1));
    });
    ok &= strip(dir + "/led.png", 2, LED_BOX, sc, [](cairo_t* cr, int i) {
        led(cr, 0, 0, i == 1);
    });
    ok &= pedal(dir + "/screenshot.png", kLayerAll, CSS_SCALE);
    ok &= pedal(dir + "/thumbnail.png", kLayerAll, CSS_SCALE * 0.3);

    ok &= write_modgui_text(dir);
    if (g_fractional) {
        std::fprintf(stderr, "error: fix the layout in Artwork.hpp (positions must snap to "
                             "1.25 design units)\n");
        return 1;
    }
    return ok ? 0 : 1;
}
