#pragma once
#include "graphics.hpp"

// Each server gets a small procedural planet. The same artwork is used in all views.
inline void Canvas::planet(int id, float x, float y, float size) {
    int i = id % 8;
    if (!planets[i]) {
        constexpr Color ramps[][4] = {
            {0x21154d, 0x5e42bc, 0xb493ff, 0xffdbff}, {0x132260, 0x175db7, 0x40c7ef, 0xd1faff},
            {0x40164d, 0xac4288, 0xf28aaf, 0xffdbcc}, {0x56233f, 0xc96248, 0xffb361, 0xffefd4},
            {0x122e57, 0x0c8f99, 0x62e6bf, 0xe3ffe9}, {0x21243f, 0x505e87, 0x9bafc8, 0xf4f7ff},
            {0x691c37, 0xe45435, 0xff9d35, 0xfff799}, {0x271b69, 0x505dda, 0x8fb1ff, 0xe5ecff}};
        constexpr int n = 128;
        vector<unsigned> pixels(n * n);
        bool ring = i == 0 || i == 3 || i == 7;
        for (int py = 0; py < n; py++)
            for (int px = 0; px < n; px++) {
                float u = (px - 63.5f) / 64, v = (py - 63.5f) / 64;
                float a = i % 2 ? .37f : -.42f;
                float X = u * cosf(a) + v * sinf(a), Y = v * cosf(a) - u * sinf(a);
                float radius = ring ? .69f : .86f, r = hypotf(u, v) / radius;
                float orbit = hypotf(X, Y * 3.9f);
                Color color = 0;
                auto &pal = ramps[i];
                if (r <= 1) {
                    float z = sqrtf(1 - r * r);
                    float lat = (Y / radius - .15f * z);
                    float cloud =
                        .08f * sinf(18 * lat + i + 1.5f * sinf(X * 5)) + .04f * sinf(39 * lat - X);
                    if (i == 1 || i == 4)
                        cloud += sinf(9 * lat + 3 * sinf(X * 6 + lat)) > .5f ? .12f : -.09f;
                    float k = .3f + .42f * z - .32f * u - .38f * v + cloud;
                    if (i == 5)
                        k = floorf(k * 7) / 7;
                    color = k < .45f   ? mix(pal[0], pal[1], k / .45f)
                            : k < .88f ? mix(pal[1], pal[2], (k - .45f) / .43f)
                                       : mix(pal[2], pal[3], (k - .88f) * 3);
                    if (r > .94f)
                        color = mix(color, pal[2], (r - .94f) * 6);
                }
                if (ring && orbit > .78f && orbit < 1.06f && (Y > 0 || r > 1))
                    color = mix(pal[1], pal[3], orbit < .94f ? .86f : .47f);
                if (color)
                    pixels[py * n + px] = 0xff000000 | color;
            }
        auto props =
            BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        require(rt->CreateBitmap(SizeU(n, n), pixels.data(), n * 4, props, &planets[i]));
    }
    rt->DrawBitmap(planets[i % 8].Get(), at(x - size / 2, y - size / 2, size, size));
}

// Low-resolution night sky, in the palette of the supplied black-hole logo.
inline void Canvas::stars(RegionF dest) {
    int bucket = int((dest.bottom - dest.top) / 8);
    if (bucket != skyHeight) {
        landscape.Reset();
        skyHeight = bucket;
    }
    if (!landscape) {
        constexpr int w = 160, h = 218;
        float scale = (dest.bottom - dest.top) / (dest.right - dest.left) * w / h;
        float radius = std::clamp(scale + .12f, .6f, 1.f);
        vector<unsigned> pixels(w * h);
        unsigned seed = 107;
        auto rng = [&]() {
            seed = 1664525u * seed + 1013904223u;
            return (seed >> 8) / 16777216.f;
        };
        auto put = [&](int x, int y, Color c) {
            if (x >= 0 && x < w && y >= 0 && y < h)
                pixels[y * w + x] = 0xff000000 | c;
        };
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                float distance = hypotf((x - 94) * .58f, (y - 157) * 1.2f);
                float t = std::clamp((135 - distance) / 120, 0.f, 1.f);
                Color col = mix(rail, 0x342967, t * t);
                float band = sinf(x * .031f) * 9 + y + .29f * x;
                col = mix(col, 0x6042a2,
                          t * t * max(0.f, 1 - fabsf(band - 147) / 32) * (.18f + rng() * .33f));
                col = mix(col, 0x9772db, std::clamp((y - 126.f) / 53, 0.f, 1.f) * t * .94f);
                put(x, y, col);
            }
        for (int n = 0; n < 320; n++) {
            int x = int(rng() * w), y = int(rng() * 178);
            put(x, y, mix(rail, 0xd2eaff, rng() * min(y / 90.f, 1.f) * .86f));
        }
        for (auto star :
             vector<Pt>{{23, 136}, {102, 78}, {41, 65}, {140, 122}, {120, 147}, {66, 109}, {13, 93}}) {
            for (int d = -2; d <= 2; d++) {
                Color color = mix(0x292753, 0xfff7cd, 1 - abs(d) * .37f);
                put(int(star.x) + d, int(star.y), color);
                put(int(star.x), int(star.y) + d, color);
            }
        }
        for (int dy = -42; dy <= 42; dy++)
            for (int dx = -48; dx <= 48; dx++) {
                float x = dx / radius, y = dy * scale / radius;
                float r = hypotf(x, y);
                float a = .89f * x - .45f * y, b = .45f * x + .89f * y;
                float ring = hypotf(a, b * 5.2f);
                Color color = 0;
                if (r < 26) {
                    float lit = std::clamp(.52f - (x + y * .36f) / 44 + .08f * sinf(b * .59f), 0.f, 1.f);
                    color = mix(0x272050, 0xa780f2, floorf(lit * 7) / 7);
                    if (r > 24.5f && x + y < 0)
                        color = 0xc0adff;
                }
                if (ring < 47 && ring > 30 && (r >= 26 || b > 0))
                    color = ring < 39 ? 0xb295f9 : ring > 41 ? 0x7263c5 : 0x493c8b;
                if (color)
                    put(dx + 61, dy + 111, color);
            }
        for (int x = -6; x < 7; x++)
            for (int y = -12; y < 13; y++)
                if (x * x + y * y * scale * scale < 38 * radius * radius)
                    put(128 + x, 91 + y, mix(0x3f347f, 0x7ab7ef, .36f - x * .11f - y * .04f));
        for (int layer = 0; layer < 4; layer++) {
            constexpr Color ridge[] = {0x53418b, 0x362a6a, 0x211e47, 0x14162e};
            float jitter = 0;
            for (int x = 0; x < w; x++) {
                jitter = jitter * .88f + (rng() - .5f) * 3;
                float peak = abs(x - 78) * .26f;
                int start = int(172 + layer * 14 - peak + 7 * sinf(x * .07f + layer * 5) +
                                4 * sinf(x * .16f + layer * 2) + jitter);
                for (int y = start; y < h; y++)
                    put(x, y, mix(ridge[layer], rail, (y - 194) / 23.f));
            }
        }
        auto props =
            BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        require(rt->CreateBitmap(SizeU(w, h), pixels.data(), w * 4, props, &landscape));
    }
    rt->DrawBitmap(landscape.Get(), dest, 1, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
}
inline void Canvas::chart(int n, float x, float y, float w, float h, Color color) {
    static constexpr float data[4][16] = {
        {4, 4, 4, 6, 6, 6, 5, 5, 7, 7, 7, 7, 7, 6, 6, 7},
        {0, 0, 1, 1, 0, 0, 0, 0, 3, 1, 1, 1, 2, 2, 1, 2},
        {9, 11, 11, 16, 16, 18, 19, 8, 8, 10, 11, 19, 21, 20, 24, 26},
        {152, 211, 183, 270, 227, 296, 343, 241, 186, 251, 225, 285, 188, 261, 238, 234}};
    auto v = data[n];
    auto [lo, hi] = std::minmax_element(v, v + 16);
    vector<Pt> p;
    for (int i = 0; i < 15; i++)
        for (int k = 0; k < 8; k++) {
            float t = k / 8.f, f = v[i] + (v[i + 1] - v[i]) * t * t * (3 - 2 * t);
            p.push_back({x + w * (i + t) / 15, y + h * (1 - (f - *lo) / (*hi - *lo))});
        }
    p.push_back({x + w, y + h * (1 - (v[15] - *lo) / (*hi - *lo))});
    D2D1_GRADIENT_STOP stops[] = {{0, ColorF(color, .28f)}, {1, ColorF(color, 0)}};
    ComPtr<ID2D1GradientStopCollection> colors;
    require(rt->CreateGradientStopCollection(stops, 2, &colors));
    ComPtr<ID2D1LinearGradientBrush> gradient;
    require(rt->CreateLinearGradientBrush(LinearGradientBrushProperties({x, y}, {x, y + h + 12}),
                                          colors.Get(), &gradient));
    auto area = p;
    area.push_back({x + w, y + h + 12});
    area.push_back({x, y + h + 12});
    path(area, color, 0, gradient.Get());
    path(p, color, 1.8f);
    circle(x + w, p.back().y, 5, color, 0, .18f);
    circle(x + w, p.back().y, 2.5f, color);
}
