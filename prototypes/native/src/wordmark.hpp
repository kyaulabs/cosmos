#pragma once
#include "wordmark_data.hpp"

namespace wordmark {
// The same shapes and winding order feed Direct2D and Cairo. The symbol alone
// is used for window and tray icons. A new move closes the previous contour.
template <class Pen> void trace(unsigned layer, Pen &pen) {
    unsigned i = layer ? layers[layer - 1].end : 0;
    // Coordinate deltas wrap modulo 65536 within the bounds of each shape.
    unsigned short x = 0, y = 0;
    auto next = [&] {
        x += paths[i++];
        y += paths[i++];
        return Pt{(x + layers[layer].origin) * .01f, y * .01f};
    };
    bool open = false;
    while (i < layers[layer].end) {
        int command = paths[i++];
        Pt p = next();
        if (command == 1) {
            if (open)
                pen.close();
            pen.move(p);
            open = true;
        } else if (command == 2)
            pen.line(p);
        else {
            Pt b = next(), end = next();
            pen.curve(p, b, end);
        }
    }
    pen.close();
}
} // namespace wordmark
