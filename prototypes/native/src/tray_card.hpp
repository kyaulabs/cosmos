#pragma once
#include "graphics.hpp"

// Fixed logical size. Both backends paint the same aggregate-only card.
struct TrayCard : Canvas {
    static constexpr int width = 336, height = 165;

    // A low-resolution horizon with a quiet margin behind the wordmark.
    static vector<unsigned> horizon() {
        constexpr Color sky[] = {0x0e1429, 0x222151, 0x47397f, 0x9e76df, 0xffafa9};
        constexpr Color bands[] = {0x2b245d, 0x3e2c7e, 0x503a97, 0x6645b3, 0x8159d0,
                                   0x986eea, 0xb791ff, 0xceb3ff, 0xffe1ff};
        constexpr Color hills[] = {0x6b54af, 0x453886, 0x302761, 0x1b1c36};
        vector<unsigned> pixels(252 * 72, 0x141625);
        auto dot = [&](int x, int y) -> Color & { return pixels[y * 252 + x + 9]; };
        unsigned seed = 243;
        auto random = [&]() {
            seed = 1664525u * seed + 1013904223u;
            return (seed >> 8) / 16777216.f;
        };
        for (int x = 0; x < 243; ++x)
            for (int y = 0; y < 72; ++y) {
                float level = min(3.99f, (y + .125f * x) / 18.28f);
                auto &c = dot(x, y);
                c = mix(sky[int(level)], sky[int(level) + 1], level - int(level));
                float t = 1 - fabsf(y + .32f * x - 88 + 5 * sinf(x / 19.f) + 1.8f * sinf(x / 7.f)) / 19;
                if (y < 62 && t > 0)
                    c = mix(c, 0x8f61df, t * t * (.18f + random() * .27f));
            }
        for (int i = 0; i < 225; ++i) {
            int x = int(random() * 243), y = int(random() * 55);
            auto &c = dot(x, y);
            c = mix(c, i % 4 ? 0xb7caff : 0xffeaa4, .22f + .78f * random());
        }
        for (auto [x, y] : {std::pair{98, 14}, {153, 22}, {212, 9}, {223, 39}, {169, 11}, {127, 29}}) {
            dot(x - 1, y) = dot(x + 1, y) = dot(x, y + 1) = dot(x, y - 1) = 0xd0cbf8;
            dot(x, y) = 0xfff6bd;
        }
        for (int x = -4; x <= 4; ++x)
            for (int y = -4; y <= 4; ++y)
                if (x * x + y * y <= 16)
                    dot(222 + x, 20 + y) = mix(0x28285d, 0xa9e0ff, .41f - x * .1f - y * .09f);
        for (int x = -36; x <= 36; ++x)
            for (int y = -21; y <= 21; ++y) {
                float u = .902f * x - .432f * y, v = .432f * x + .902f * y;
                float r = hypotf(float(x), float(y)), ring = hypotf(u, v * 5);
                auto &c = dot(185 + x, 31 + y);
                if (r < 18.5f) {
                    float k = 3.5f - .135f * x - .125f * y + .4f * sinf(v * .95f) + .6f * cosf(v * .47f);
                    c = r > 17.1f && x + y < 0 ? 0xe7ccff : bands[std::clamp(int(k), 0, 8)];
                }
                if (ring > 22 && ring < 34.7f && (r > 18.5f || v > 0))
                    c = ring > 33 ? 0x9873ed : ring > 30 ? 0x805dbc : ring > 28 ? 0x493678
                                          : ring > 24 ? 0xcfadff : 0xf2dfff;
            }
        for (int k = 0; k < 4; ++k) {
            float jitter = 0;
            for (int x = 0; x < 243; ++x) {
                jitter = jitter * .85f + random() * 2.8f - 1.4f;
                float y = 47 + k * 6 + 5 * sinf(x * .077f + k * 1.9f) + 3 * sinf(x * .157f + k) +
                          2 * sinf(x * .257f + .3f * k) + jitter + max(0, 22 - abs(x - 186)) * .36f;
                for (int row = int(roundf(y)); row < 72; ++row)
                    dot(x, row) = hills[k];
            }
        }
        for (int y = 0; y < 72; ++y)
            for (int x = 0; x < 252; ++x) {
                auto &c = pixels[y * 252 + x];
                float f = x < 88 ? .04f + x * .002f : .216f + (x - 88) * .008f;
                c = 0xff000000 | mix(0x141625, c, f);
                if (y < 11 && hypotf(float(max(0, max(10 - x, x - 241))), float(10 - y)) > 10.5f)
                    c = 0;
            }
        return pixels;
    }
    void paint(const TraySummary &s) {
        fill(at(0, 0, width, height), 0x1e2032, 14);
        static const auto sky = horizon();
        bitmap(landscape, 252, 72, sky);
        draw(landscape, at(0, 0, width, 96), true);
        draw(logo, at(17, s.offline || s.paused ? 15.f : 33.f, 110, 30));
        float left = 17;
        auto chip = [&](int count, bool offline) {
            if (!count)
                return;
            Color c = offline ? 0xff9aad : 0xdedaf6;
            auto value = to_wstring(count);
            float w = 85 + 7.f * (value.size() - 1);
            auto rect = at(left, 57, w, 23);
            fill(rect, 0x141625, 7, .8f);
            fill(rect, offline ? 0xff5878 : 0x9080ca, 7, .16f);
            outline(rect, offline ? 0x784156 : 0x50496c, 7);
            circle(left + 14, 68.5f, 5.5f, c, 1.25f);
            icon(offline ? Close : Pause, left + 14, 68.5f, 9, c, 3);
            text(value + (offline ? L" offline" : L" paused"), left + 25, 57, w - 26, 23, 12, c, 600);
            left += w + 6;
        };
        chip(s.offline, true);
        chip(s.paused, false);
        fill(at(0, 96, width, 1), 0x34354b);
        for (float x : {109.f, 216.f})
            fill(at(x, 117, 1, 26), 0x3a3b50);
        auto stat = [&](float x, Icon glyph, Color c, const wstring &value, const wchar_t *label, float w) {
            circle(x, 130, 15.5f, c, 0, .11f);
            icon(glyph, x, 130, 18, c);
            float size = min(20.f, w / (.59f * value.size()));
            text(value, x + 22, 107, w, 25, size, 0xf4f5ff, 600);
            text(label, x + 22, 131, w, 17, 12, 0xc3c7dd);
        };
        stat(31.5f, Pulse, 0x5ee3bd, to_wstring(s.online) + L"/" + to_wstring(s.total), L"Online", 53);
        stat(138.5f, Warning, 0xffc46f, to_wstring(s.issues), s.issues == 1 ? L"Issue" : L"Issues", 52);
        stat(245.5f, Box, 0xb5a0ff, to_wstring(s.updates), s.updates == 1 ? L"Update" : L"Updates", 61);
        outline(at(.5f, .5f, width - 1, height - 1), 0x40435d, 13.5f);
    }
};
