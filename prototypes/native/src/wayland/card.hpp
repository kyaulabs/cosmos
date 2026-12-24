#pragma once

inline Image renderTrayCard(const TraySummary &summary) {
    auto image = surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, TrayCard::width * 2,
                                                   TrayCard::height * 2));
    std::unique_ptr<cairo_t, decltype(&cairo_destroy)> ctx(cairo_create(image.get()), cairo_destroy);
    TrayCard card;
    card.init();
    card.begin(ctx.get(), 2);
    card.paint(summary);
    if (cairo_status(ctx.get()) != CAIRO_STATUS_SUCCESS)
        throw std::runtime_error("Tray rendering failed.");
    cairo_surface_flush(image.get());
    return image;
}

inline void previewTrayCard(const TraySummary &summary) {
    if (cairo_surface_write_to_png(renderTrayCard(summary).get(), "preview/tray-card.png") !=
        CAIRO_STATUS_SUCCESS)
        throw std::runtime_error("Could not write tray preview.");
}

// Plasma 6 displays the subtitle as Qt AutoText. Keep the PNG in memory and
// send only a fixed tag, numeric counts and our embedded artwork to the shell.
inline std::string plasmaTip(const TraySummary &summary) {
    auto image = renderTrayCard(summary);
    auto bytes = g_byte_array_new();
    auto append = [](void *data, const unsigned char *p, unsigned n) {
        g_byte_array_append(static_cast<GByteArray *>(data), p, n);
        return CAIRO_STATUS_SUCCESS;
    };
    auto status = cairo_surface_write_to_png_stream(image.get(), append, bytes);
    auto png = status == CAIRO_STATUS_SUCCESS ? g_base64_encode(bytes->data, bytes->len) : nullptr;
    g_byte_array_unref(bytes);
    if (!png)
        return {};
    std::string tag = "<img width=\"336\" height=\"165\" alt=\"COSMOS " + utf8(summary.tooltipBody()) +
                      "\" src=\"data:image/png;base64," + png + "\" />";
    g_free(png);
    std::replace(tag.begin(), tag.end(), '\n', ' ');
    return tag;
}
