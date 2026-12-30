#pragma once
#include <cairo.h>
#include <pango/pangocairo.h>
#include <memory>
#include <optional>
#include <cstring>
#include <stdexcept>
#include "../fonts.hpp"

struct Pt {
    float x, y;
};
struct RegionF {
    float left, top, right, bottom;
};
using Image = std::shared_ptr<cairo_surface_t>;
inline Image surface(cairo_surface_t *p) {
    Image result(p, cairo_surface_destroy);
    if (cairo_surface_status(p) != CAIRO_STATUS_SUCCESS)
        throw std::runtime_error("Could not create a drawing surface.");
    return result;
}
#include "../wordmark.hpp"

struct LogoPen {
    cairo_t *ctx;
    void move(Pt p) { cairo_move_to(ctx, p.x, p.y); }
    void line(Pt p) { cairo_line_to(ctx, p.x, p.y); }
    void curve(Pt a, Pt b, Pt end) { cairo_curve_to(ctx, a.x, a.y, b.x, b.y, end.x, end.y); }
    void close() { cairo_close_path(ctx); }
};
inline void paintLogo(cairo_t *ctx, RegionF dest, bool symbol) {
    LogoPen pen{ctx};
    cairo_save(ctx);
    cairo_new_path(ctx);
    cairo_translate(ctx, dest.left, dest.top);
    cairo_scale(ctx, (dest.right - dest.left) / (symbol ? wordmark::height : wordmark::width),
                (dest.bottom - dest.top) / wordmark::height);
    cairo_set_fill_rule(ctx, CAIRO_FILL_RULE_WINDING);
    cairo_set_line_join(ctx, CAIRO_LINE_JOIN_MITER);
    cairo_set_line_width(ctx, 8);
    auto n = symbol ? wordmark::symbolCount : std::size(wordmark::layers);
    for (unsigned i = 0; i < n; ++i) {
        auto &layer = wordmark::layers[i];
        wordmark::trace(i, pen);
        auto c = layer.color;
        cairo_set_source_rgb(ctx, (c >> 16 & 255) / 255., (c >> 8 & 255) / 255., (c & 255) / 255.);
        if (layer.stroke) {
            cairo_fill_preserve(ctx);
            cairo_set_source_rgb(ctx, 20. / 255, 20. / 255, 20. / 255);
            cairo_stroke(ctx);
        } else
            cairo_fill(ctx);
    }
    cairo_restore(ctx);
}
inline Image trayIcon(int state, int size, std::optional<Color> tint = {}) {
    auto img = surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size));
    auto ctx = cairo_create(img.get());
    if (!tint)
        paintLogo(ctx, {0, 0, float(size), float(size)}, true);
    else {
        LogoPen pen{ctx};
        double scale = size / double(wordmark::blackholeSize);
        cairo_save(ctx);
        cairo_scale(ctx, scale, scale);
        wordmark::traceBlackhole(pen);
        Color c = *tint;
        cairo_set_source_rgb(ctx, (c >> 16 & 255) / 255., (c >> 8 & 255) / 255., (c & 255) / 255.);
        cairo_fill(ctx);
        cairo_restore(ctx);
    }
    if (state) {
        cairo_arc(ctx, .75 * size, .75 * size, .245 * size, 0, 2 * M_PI);
        cairo_set_source_rgb(ctx, .04, .05, .09);
        cairo_fill(ctx);
        cairo_arc(ctx, .75 * size, .75 * size, .19 * size, 0, 2 * M_PI);
        cairo_set_source_rgb(ctx, 1, state == 2 ? 51. / 255 : 206. / 255,
                             state == 2 ? 74. / 255 : 36. / 255);
        cairo_fill(ctx);
    }
    cairo_destroy(ctx);
    return img;
}

inline std::string iconPng(int size) {
    auto image = trayIcon(0, size);
    std::string png;
    auto append = [](void *target, const unsigned char *bytes, unsigned n) {
        static_cast<std::string *>(target)->append(reinterpret_cast<const char *>(bytes), n);
        return CAIRO_STATUS_SUCCESS;
    };
    if (cairo_surface_write_to_png_stream(image.get(), append, &png) != CAIRO_STATUS_SUCCESS)
        return {};
    return png;
}

struct Drawing {
    cairo_t *ctx = nullptr;
    PangoLayout *layout = nullptr;
    Image landscape;
    std::array<Image, 8> planets;
    std::array<Image, 3> trayImages;
    int skyHeight = 0;
    ~Drawing() {
        if (layout)
            g_object_unref(layout);
    }
    Fonts *typefaces = nullptr;
    void init() {
        static Fonts embedded;
        typefaces = &embedded;
    }
    void begin(cairo_t *cr, float scale) {
        ctx = cr;
        cairo_scale(ctx, scale, scale);
        cairo_set_line_cap(ctx, CAIRO_LINE_CAP_ROUND);
        cairo_set_line_join(ctx, CAIRO_LINE_JOIN_ROUND);
        if (!layout)
            layout = pango_cairo_create_layout(ctx);
        pango_context_set_round_glyph_positions(pango_layout_get_context(layout), false);
        pango_cairo_update_layout(ctx, layout);
    }
    void ink(Color c, float alpha = 1) {
        cairo_set_source_rgba(ctx, (c >> 16 & 255) / 255., (c >> 8 & 255) / 255., (c & 255) / 255., alpha);
    }
    void clear(Color c) {
        ink(c);
        cairo_paint(ctx);
    }
    void rect(RegionF r, double rad = 0) {
        if (rad <= 0) {
            cairo_rectangle(ctx, r.left, r.top, r.right - r.left, r.bottom - r.top);
            return;
        }
        rad = std::min({rad, (r.right - r.left) * .5, (r.bottom - r.top) * .5});
        cairo_new_sub_path(ctx);
        cairo_arc(ctx, r.right - rad, r.top + rad, rad, -M_PI_2, 0);
        cairo_arc(ctx, r.right - rad, r.bottom - rad, rad, 0, M_PI_2);
        cairo_arc(ctx, r.left + rad, r.bottom - rad, rad, M_PI_2, M_PI);
        cairo_arc(ctx, r.left + rad, r.top + rad, rad, M_PI, 3 * M_PI_2);
        cairo_close_path(ctx);
    }
    void clip(RegionF r) {
        cairo_save(ctx);
        rect(r);
        cairo_clip(ctx);
    }
    void unclip() { cairo_restore(ctx); }
    void stroke(float s) {
        if (!s)
            cairo_fill(ctx);
        else {
            cairo_set_line_width(ctx, s);
            cairo_stroke(ctx);
        }
    }
    void fill(RegionF r, Color c, float rad = 0, float alpha = 1) {
        rect(r, rad);
        ink(c, alpha);
        cairo_fill(ctx);
    }
    void outline(RegionF r, Color c, float rad = 0, float width = 1) {
        rect(r, rad);
        ink(c);
        stroke(width);
    }
    void line(float x, float y, float u, float v, Color c, float s = 1) {
        cairo_move_to(ctx, x, y);
        cairo_line_to(ctx, u, v);
        ink(c);
        stroke(s);
    }
    void circle(float x, float y, float rad, Color c, float s = 0, float alpha = 1) {
        cairo_new_sub_path(ctx);
        cairo_arc(ctx, x, y, rad, 0, 2 * M_PI);
        ink(c, alpha);
        stroke(s);
    }
    void oval(float x, float y, float rx, float ry, Color c, float width) {
        cairo_save(ctx);
        cairo_translate(ctx, x, y);
        cairo_scale(ctx, rx, ry);
        cairo_new_sub_path(ctx);
        cairo_arc(ctx, 0, 0, 1, 0, 2 * M_PI);
        cairo_restore(ctx);
        ink(c);
        stroke(width);
    }
    void trace(const vector<Pt> &p) {
        cairo_move_to(ctx, p.front().x, p.front().y);
        for (auto point : p)
            cairo_line_to(ctx, point.x, point.y);
    }
    void path(const vector<Pt> &p, Color c, float s = 0) {
        trace(p);
        ink(c);
        stroke(s);
    }
    void fade(const vector<Pt> &p, Color c, float x, float y, float h) {
        auto g = cairo_pattern_create_linear(x, y, x, y + h + 12);
        for (int i : {0, 1})
            cairo_pattern_add_color_stop_rgba(g, i, (c >> 16 & 255) / 255., (c >> 8 & 255) / 255.,
                                              (c & 255) / 255., i ? 0 : .28);
        cairo_set_source(ctx, g);
        trace(p);
        cairo_fill(ctx);
        cairo_pattern_destroy(g);
    }
    cairo_matrix_t beginIcon(float x, float y, float d) {
        cairo_matrix_t m;
        cairo_get_matrix(ctx, &m);
        cairo_translate(ctx, x - d / 2, y - d / 2);
        cairo_scale(ctx, d / 24, d / 24);
        return m;
    }
    void endIcon(const cairo_matrix_t &m) { cairo_set_matrix(ctx, &m); }
    void reset(Image &i) { i.reset(); }
    void bitmap(Image &i, int w, int h, const vector<unsigned> &pixels) {
        i = surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h));
        memcpy(cairo_image_surface_get_data(i.get()), pixels.data(), pixels.size() * 4);
        cairo_surface_mark_dirty(i.get());
    }
    void drawLogo(RegionF dest) { paintLogo(ctx, dest, false); }
    void draw(const Image &i, RegionF dest, bool nearest = false) {
        clip(dest);
        cairo_translate(ctx, dest.left, dest.top);
        cairo_scale(ctx, (dest.right - dest.left) / cairo_image_surface_get_width(i.get()),
                    (dest.bottom - dest.top) / cairo_image_surface_get_height(i.get()));
        cairo_set_source_surface(ctx, i.get(), 0, 0);
        cairo_pattern_set_filter(cairo_get_source(ctx), nearest ? CAIRO_FILTER_NEAREST : CAIRO_FILTER_BEST);
        cairo_paint(ctx);
        unclip();
    }
    void layoutText(const wstring &s, float size, int weight, bool mono = false) {
        auto font = pango_font_description_new();
        if (mono && typefaces) {
            pango_font_description_set_family(font, "Operator Mono");
            pango_font_description_set_style(font, PANGO_STYLE_ITALIC);
            pango_font_description_set_weight(font, PangoWeight(typefaces->weights[weight >= 600]));
            auto attrs = pango_attr_list_new();
            pango_attr_list_insert(attrs, pango_attr_font_features_new("liga=1,calt=1"));
            pango_layout_set_attributes(layout, attrs);
            pango_attr_list_unref(attrs);
        } else {
            pango_layout_set_attributes(layout, nullptr);
            pango_font_description_set_family(font, utf8(uiFamily).c_str());
            pango_font_description_set_weight(font, PangoWeight(uiWeight(weight)));
        }
        pango_font_description_set_absolute_size(font, size * PANGO_SCALE);
        pango_layout_set_font_description(layout, font);
        pango_font_description_free(font);
        auto value = utf8(s);
        pango_layout_set_single_paragraph_mode(layout, true);
        pango_layout_set_text(layout, value.c_str(), int(value.size()));
    }
    void text(const wstring &s, float x, float y, float w, float h, float size, Color c = white,
              int weight = 400, Align align = Start, bool mono = false) {
        if (s.empty() || w <= 0 || h <= 0)
            return;
        layoutText(s, size, weight, mono);
        pango_layout_set_width(layout, int(w * PANGO_SCALE));
        pango_layout_set_height(layout, -1);
        pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
        pango_layout_set_alignment(layout, align == Center ? PANGO_ALIGN_CENTER
                                           : align == End  ? PANGO_ALIGN_RIGHT
                                                           : PANGO_ALIGN_LEFT);
        int height = 0;
        pango_layout_get_pixel_size(layout, nullptr, &height);
        clip({x, y, x + w, y + h});
        ink(c);
        cairo_move_to(ctx, x, roundf(y + (h - height) * .5f));
        pango_cairo_show_layout(ctx, layout);
        cairo_new_path(ctx);
        unclip();
    }
    int measure(const wstring &value, int size = 14, int weight = 400) {
        layoutText(value, size, weight);
        pango_layout_set_width(layout, -1);
        int width = 0;
        pango_layout_get_pixel_size(layout, &width, nullptr);
        return width;
    }
};
