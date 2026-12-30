#pragma once
#include <iterator>
#include "wordmark_data.hpp"

namespace wordmark {
// Direct2D and Cairo share the winding order. Each move closes the previous contour.
template <class Pen> void tracePath(const unsigned short *data, unsigned count, int origin, Pen &pen) {
    unsigned i = 0;
    // Coordinate deltas wrap modulo 65536 within the bounds of each shape.
    unsigned short x = 0, y = 0;
    auto next = [&] {
        x += data[i++];
        y += data[i++];
        return Pt{(x + origin) * .01f, y * .01f};
    };
    bool open = false;
    while (i < count) {
        int command = data[i++];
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
template <class Pen> void trace(unsigned layer, Pen &pen) {
    unsigned start = layer ? layers[layer - 1].end : 0;
    tracePath(paths + start, layers[layer].end - start, layers[layer].origin, pen);
}
template <class Pen> void traceBlackhole(Pen &pen) {
    tracePath(blackholePaths, std::size(blackholePaths), 0, pen);
}
} // namespace wordmark
