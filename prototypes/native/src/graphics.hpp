#pragma once
#include "model.hpp"
enum Align { Start, End, Center };
enum class TrayInk { Color, White, Black };
struct TrayStyle {
    bool monochrome = false, blackIcon = false;
    TrayInk shownInk = TrayInk::Color;
    TrayInk iconInk() const {
        return !monochrome ? TrayInk::Color : blackIcon ? TrayInk::Black : TrayInk::White;
    }
};
#ifdef _WIN32
#include <d2d1.h>
#include <dwrite_3.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <stdexcept>
using Microsoft::WRL::ComPtr;
using Pt = D2D1_POINT_2F;
using RegionF = D2D1_RECT_F;
inline RegionF at(float x, float y, float w, float h);
using namespace D2D1;
inline void require(HRESULT hr) {
    if (FAILED(hr))
        throw std::runtime_error("DirectX operation failed");
}
#include "fonts.hpp"
#include "wordmark.hpp"
struct LogoPen {
    ComPtr<ID2D1GeometrySink> sink;
    void move(Pt p) { sink->BeginFigure(p, D2D1_FIGURE_BEGIN_FILLED); }
    void line(Pt p) { sink->AddLine(p); }
    void curve(Pt a, Pt b, Pt end) { sink->AddBezier(BezierSegment(a, b, end)); }
    void close() { sink->EndFigure(D2D1_FIGURE_END_CLOSED); }
};
struct Drawing {
    Fonts typefaces;
    ComPtr<ID2D1Factory> d2;
    ComPtr<IDWriteFactory> dw;
    ComPtr<IWICImagingFactory> wic;
    ComPtr<ID2D1RenderTarget> rt;
    ComPtr<ID2D1SolidColorBrush> brush;
    ComPtr<ID2D1StrokeStyle> round;
    ComPtr<ID2D1Bitmap> landscape;
    std::array<ComPtr<ID2D1PathGeometry>, std::size(wordmark::layers)> logo;
    int skyHeight = 0;
    std::array<ComPtr<ID2D1Bitmap>, 8> planets;
    std::array<ComPtr<ID2D1Bitmap>, 3> trayImages;
    std::map<int, ComPtr<IDWriteTextFormat>> fonts;
    void init() {
        require(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2.GetAddressOf()));
        require(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                    reinterpret_cast<IUnknown **>(dw.GetAddressOf())));
        typefaces.load(dw.Get());
        require(
            CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)));
        require(d2->CreateStrokeStyle(StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                                            D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND),
                                      nullptr, 0, &round));
    }
    void drop() {
        rt.Reset();
        brush.Reset();
        landscape.Reset();
        for (auto &p : planets)
            p.Reset();
        for (auto &p : trayImages)
            p.Reset();
    }
    void bind() {
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        require(rt->CreateSolidColorBrush(ColorF(0u), &brush));
    }
    void drawLogo(RegionF rect, bool symbol = false) {
        const auto n = symbol ? wordmark::symbolCount : std::size(wordmark::layers);
        for (unsigned i = 0; i < n; ++i) {
            if (logo[i])
                continue;
            LogoPen pen;
            ComPtr<ID2D1PathGeometry> path;
            require(d2->CreatePathGeometry(&path));
            require(path->Open(&pen.sink));
            pen.sink->SetFillMode(D2D1_FILL_MODE_WINDING);
            wordmark::trace(i, pen);
            require(pen.sink->Close());
            logo[i] = std::move(path);
        }
        D2D1_MATRIX_3X2_F saved;
        rt->GetTransform(&saved);
        float sx = (rect.right - rect.left) / (symbol ? wordmark::height : wordmark::width);
        float sy = (rect.bottom - rect.top) / wordmark::height;
        rt->SetTransform(Matrix3x2F::Scale(sx, sy) * Matrix3x2F::Translation(rect.left, rect.top) * saved);
        for (unsigned i = 0; i < n; ++i) {
            auto &layer = wordmark::layers[i];
            rt->FillGeometry(logo[i].Get(), ink(layer.color));
            if (layer.stroke)
                rt->DrawGeometry(logo[i].Get(), ink(0x141414), 8);
        }
        rt->SetTransform(saved);
    }
    ID2D1Brush *ink(Color col, float alpha = 1) {
        brush->SetColor(ColorF(col, alpha));
        return brush.Get();
    }
    void fill(RegionF r, Color c, float rad = 0, float alpha = 1) {
        if (rad)
            rt->FillRoundedRectangle(RoundedRect(r, rad, rad), ink(c, alpha));
        else
            rt->FillRectangle(r, ink(c, alpha));
    }
    void outline(RegionF r, Color c, float rad = 0, float width = 1) {
        rt->DrawRoundedRectangle(RoundedRect(r, rad, rad), ink(c), width);
    }
    void line(float x, float y, float x2, float y2, Color c, float s = 1) {
        rt->DrawLine({x, y}, {x2, y2}, ink(c), s, round.Get());
    }
    void circle(float x, float y, float r, Color c, float s = 0, float a = 1) {
        auto shape = Ellipse({x, y}, r, r);
        if (!s)
            rt->FillEllipse(shape, ink(c, a));
        else
            rt->DrawEllipse(shape, ink(c, a), s);
    }
    void path(const vector<Pt> &p, Color c, float s = 0, ID2D1Brush *custom = nullptr) {
        ComPtr<ID2D1PathGeometry> g;
        require(d2->CreatePathGeometry(&g));
        ComPtr<ID2D1GeometrySink> sink;
        require(g->Open(&sink));
        sink->BeginFigure(p.front(), s ? D2D1_FIGURE_BEGIN_HOLLOW : D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLines(p.data() + 1, UINT(p.size() - 1));
        sink->EndFigure(s ? D2D1_FIGURE_END_OPEN : D2D1_FIGURE_END_CLOSED);
        require(sink->Close());
        if (s)
            rt->DrawGeometry(g.Get(), ink(c), s, round.Get());
        else
            rt->FillGeometry(g.Get(), custom ? custom : ink(c));
    }
    IDWriteTextFormat *textFormat(float size, int weight, bool mono) {
        auto &f = fonts[int(size * 10) * 10000 + weight * 10 + mono];
        if (!f) {
            auto &cut = typefaces.cut[weight >= 600];
            require(dw->CreateTextFormat(mono ? cut.family.c_str() : uiFamily,
                                         mono ? cut.collection.Get() : typefaces.collection.Get(),
                                         mono ? cut.weight : DWRITE_FONT_WEIGHT(uiWeight(weight)),
                                         mono ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
                                         DWRITE_FONT_STRETCH_NORMAL, size,
                                         L"en-us", &f));
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            DWRITE_TRIMMING tr = {DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            ComPtr<IDWriteInlineObject> ellipsis;
            if (SUCCEEDED(dw->CreateEllipsisTrimmingSign(f.Get(), &ellipsis)))
                f->SetTrimming(&tr, ellipsis.Get());
        }
        return f.Get();
    }
    int measure(const wstring &s, int size = 14, int weight = 400) {
        ComPtr<IDWriteTextLayout> layout;
        require(dw->CreateTextLayout(s.c_str(), UINT32(s.size()), textFormat(float(size), weight, false),
                                     4096, 64, &layout));
        DWRITE_TEXT_METRICS metrics{};
        require(layout->GetMetrics(&metrics));
        return int(ceilf(metrics.width));
    }
    void text(const wstring &s, float x, float y, float w, float h, float size, Color col = white,
              int weight = 400, Align align = Start, bool mono = false) {
        if (s.empty() || w <= 0 || h <= 0)
            return;
        auto *f = textFormat(size, weight, mono);
        f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT(align));
        if (mono) {
            ComPtr<IDWriteTextLayout> layout;
            require(dw->CreateTextLayout(s.c_str(), UINT32(s.size()), f, w, h, &layout));
            require(layout->SetTypography(typefaces.typography.Get(), {0, UINT32(s.size())}));
            rt->DrawTextLayout(Point2F(x, y), layout.Get(), ink(col), D2D1_DRAW_TEXT_OPTIONS_CLIP);
            return;
        }
        rt->DrawText(s.c_str(), UINT(s.size()), f, at(x, y, w, h), ink(col),
                     D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }

    void clear(Color c) { rt->Clear(ColorF(c)); }
    void clip(RegionF rect) { rt->PushAxisAlignedClip(rect, D2D1_ANTIALIAS_MODE_ALIASED); }
    void unclip() { rt->PopAxisAlignedClip(); }
    using Image = ComPtr<ID2D1Bitmap>;
    void reset(Image &image) { image.Reset(); }
    void bitmap(Image &image, int w, int h, const vector<unsigned> &pixels) {
        auto props =
            BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        require(rt->CreateBitmap(SizeU(w, h), pixels.data(), w * 4, props, &image));
    }
    void draw(const Image &image, RegionF dest, bool nearest = false) {
        rt->DrawBitmap(image.Get(), dest, 1,
                       nearest ? D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR
                               : D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    }
    void oval(float x, float y, float rx, float ry, Color c, float width) {
        rt->DrawEllipse(Ellipse({x, y}, rx, ry), ink(c), width);
    }
    D2D1_MATRIX_3X2_F beginIcon(float x, float y, float d) {
        D2D1_MATRIX_3X2_F save;
        rt->GetTransform(&save);
        rt->SetTransform(Matrix3x2F::Scale(d / 24, d / 24) * Matrix3x2F::Translation(x - d / 2, y - d / 2) *
                         save);
        return save;
    }
    void endIcon(const D2D1_MATRIX_3X2_F &save) { rt->SetTransform(save); }
    void fade(const vector<Pt> &area, Color color, float x, float y, float h) {
        D2D1_GRADIENT_STOP stops[] = {{0, ColorF(color, .28f)}, {1, ColorF(color, 0)}};
        ComPtr<ID2D1GradientStopCollection> colors;
        require(rt->CreateGradientStopCollection(stops, 2, &colors));
        ComPtr<ID2D1LinearGradientBrush> gradient;
        require(rt->CreateLinearGradientBrush(LinearGradientBrushProperties({x, y}, {x, y + h + 12}),
                                              colors.Get(), &gradient));
        path(area, color, 0, gradient.Get());
    }
};
#else
#include "wayland/drawing.hpp"
#endif

inline RegionF at(float x, float y, float w, float h) {
    return {x, y, x + w, y + h};
}
inline bool inside(RegionF r, float x, float y) {
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}
inline Color mix(Color a, Color b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    auto channel = [&](int n) {
        return unsigned(((a >> n) & 255) * (1 - t) + ((b >> n) & 255) * t + .5f) << n;
    };
    return channel(0) | channel(8) | channel(16);
}
struct Canvas : Drawing {
    void tunnelStatus(const Host &h, float x, float y, float width) {
        icon(SpiralGate, x + 9, y, 18, wireguardColor);
        text(h.status(), x + 22, y - 13, width - 22, 25, width < 94 ? 12.f : 13.5f, h.tint(), 500);
    }
    void icon(Icon i, float x, float y, float d, Color col, float weight = 1.75f) {
        if (i == None)
            return;
        auto save = beginIcon(x, y, d);
        auto l = [&](std::initializer_list<Pt> pts) { path(pts, col, weight); };
        auto o = [&](float a, float b, float r) { circle(a, b, r, col, weight); };
        auto dot = [&](float a, float b) { circle(a, b, 1.25f, col); };
        auto box = [&](float a, float b, float w, float h, float r = 1.6f) {
            outline(at(a, b, w, h), col, r, weight);
        };
        switch (i) {
        case Overview:
            for (int n = 0; n < 4; n++)
                box(3.f + 10 * (n % 2), 3.f + 10 * (n / 2), 7, 7);
            break;
        case Server:
            for (float t : {3.f, 14.f}) {
                box(2, t, 20, 7, 2);
                dot(6, t + 3.5f);
                line(14, t + 3.5f, 18, t + 3.5f, col, weight);
            }
            break;
        case Shield:
            l({{3, 5}, {12, 2}, {21, 5}, {21, 13}, {19, 17}, {12, 22}, {5, 17}, {3, 13}, {3, 5}});
            l({{8, 12}, {11, 15}, {16, 9}});
            break;
        case Pulse:
            l({{1, 12}, {6, 12}, {10, 3}, {14, 21}, {18, 12}, {23, 12}});
            break;
        case Cube:
        case Box:
            l({{12, 2}, {21, 7}, {21, 17}, {12, 22}, {3, 17}, {3, 7}, {12, 2}});
            l({{3, 7}, {12, 12}, {21, 7}});
            l({{12, 12}, {12, 22}});
            if (i == Box)
                l({{7.5, 4.5}, {16.5, 9.5}, {16.5, 13}});
            break;
        case Home:
            l({{3, 10},
               {12, 2.5},
               {21, 10},
               {21, 21},
               {15, 21},
               {15, 14},
               {9, 14},
               {9, 21},
               {3, 21},
               {3, 10}});
            break;
        case Globe:
            o(12, 12, 9.5);
            oval(12, 12, 4, 9.5, col, weight);
            l({{3, 12}, {21, 12}});
            break;
        case Chip:
            box(5, 5, 14, 14, 2);
            box(9, 9, 6, 6, 1);
            for (float n : {8.f, 12.f, 16.f})
                for (float a : {2.f, 19.f}) {
                    line(a, n, a + 3, n, col, weight);
                    line(n, a, n, a + 3, col, weight);
                }
            break;
        case Database:
            oval(12, 5, 8, 3, col, weight);
            l({{4, 5}, {4, 19}, {7, 21}, {12, 22}, {17, 21}, {20, 19}, {20, 5}});
            l({{4, 12}, {8, 14}, {16, 14}, {20, 12}});
            break;
        case Cloud:
            l({{7, 19},
               {4, 18},
               {2, 15},
               {3, 11},
               {6, 10},
               {8, 6},
               {12, 5},
               {16, 6},
               {18, 10},
               {21, 11},
               {22, 15},
               {20, 18},
               {17, 19},
               {7, 19}});
            break;
        case Layers:
            l({{2, 8}, {12, 3}, {22, 8}, {12, 13}, {2, 8}});
            l({{2, 12}, {12, 17}, {22, 12}});
            l({{2, 16}, {12, 21}, {22, 16}});
            break;
        case FolderIcon:
            l({{2, 5}, {9, 5}, {11, 8}, {22, 8}, {22, 20}, {2, 20}, {2, 5}});
            break;
        case Settings: {
            vector<Pt> p;
            for (int n = 0; n <= 32; n++) {
                float a = n * .19634954f + .0981748f, r = n % 4 < 2 ? 10.5f : 8.4f;
                p.push_back({12 + r * cosf(a), 12 + r * sinf(a)});
            }
            path(p, col, weight);
            o(12, 12, 3.5);
            break;
        }
        case Plus:
            l({{4, 12}, {20, 12}});
            l({{12, 4}, {12, 20}});
            break;
        case Refresh:
            for (int n : {0, 1}) {
                vector<Pt> p;
                for (int k = 0; k <= 20; k++) {
                    float a = .26f + k * .120f + n * 3.14159f;
                    p.push_back({12 + 9 * cosf(a), 12 + 9 * sinf(a)});
                }
                path(p, col, weight);
            }
            l({{3.5, 12}, {3.5, 16.5}, {8, 16.5}});
            l({{20.5, 12}, {20.5, 7.5}, {16, 7.5}});
            break;
        case Find:
            o(10.5, 10.5, 7.5);
            l({{16, 16}, {21, 21}});
            break;
        case Filter:
            l({{3, 7}, {6, 7}});
            o(9, 7, 2.5);
            l({{12, 7}, {21, 7}});
            l({{3, 17}, {12, 17}});
            o(15, 17, 2.5);
            l({{18, 17}, {21, 17}});
            break;
        case Arrow:
            l({{3, 12}, {20, 12}});
            [[fallthrough]];
        case Right:
            l({{9, 5}, {16, 12}, {9, 19}});
            break;
        case Left:
            l({{15, 5}, {8, 12}, {15, 19}});
            break;
        case Down:
            l({{5, 9}, {12, 16}, {19, 9}});
            break;
        case Close:
            l({{5, 5}, {19, 19}});
            l({{5, 19}, {19, 5}});
            break;
        case Padlock:
            box(4, 10, 16, 11, 2);
            l({{7, 10}, {7, 6}, {9, 3}, {12, 2}, {15, 3}, {17, 6}, {17, 10}});
            l({{12, 14}, {12, 17}});
            break;
        case Quantum:
            o(12, 12, 10.6f);
            for (int n = 0; n < 3; ++n) {
                vector<Pt> orbit;
                float angle = n * 1.047198f;
                for (int j = 0; j <= 32; ++j) {
                    float u = 7.6f * sinf(j * .19635f), v = 3.1f * cosf(j * .19635f);
                    orbit.push_back({12 + u * cosf(angle) - v * sinf(angle),
                                     12 + u * sinf(angle) + v * cosf(angle)});
                }
                path(orbit, col, 1.05f);
            }
            circle(12, 12, 1.6f, 0xadffcf);
            break;
        case CheckCircle:
            o(12, 12, 10);
            l({{7.5, 12}, {10.5, 15}, {16.5, 9}});
            break;
        case Check:
            l({{4, 12}, {10, 18}, {20, 6}});
            break;
        case Warning:
            l({{12, 2}, {22, 21}, {2, 21}, {12, 2}});
            l({{12, 9}, {12, 13}});
            dot(12, 17);
            break;
        case Edit:
            l({{3, 21}, {4, 16}, {17, 3}, {21, 7}, {8, 20}, {3, 21}});
            l({{14, 6}, {18, 10}});
            break;
        case Trash:
            l({{3, 6}, {21, 6}});
            l({{9, 6}, {9, 3}, {15, 3}, {15, 6}});
            l({{5, 6}, {6, 21}, {18, 21}, {19, 6}});
            l({{10, 10}, {10, 17}});
            l({{14, 10}, {14, 17}});
            break;
        case Terminal:
            box(2, 4, 20, 16, 3);
            l({{6, 9}, {9, 12}, {6, 15}});
            l({{12, 15}, {17, 15}});
            break;
        case Clock:
            o(12, 12, 9.5);
            l({{12, 6}, {12, 12}, {16, 15}});
            break;
        case Network:
            for (int n = 0; n < 4; n++)
                line(4.f + n * 5, 20, 4.f + n * 5, 16.f - n * 4, col, 2.5f);
            break;
        case SpiralGate:
            path({{21.8f, 12.8f}, {21.5f, 14.9f}, {20.8f, 16.8f}, {19.8f, 18.5f}, {18.5f, 19.8f},
                  {17, 20.9f}, {15.3f, 21.6f}, {13.4f, 22}, {11.4f, 22}, {9.3f, 21.6f}, {7.4f, 20.9f},
                  {5.8f, 19.8f}, {4.4f, 18.5f}, {3.3f, 17}, {2.5f, 15.3f}, {2.1f, 13.4f}, {2, 11.5f},
                  {2.4f, 9.5f}, {3.1f, 7.6f}, {4, 6}, {5.3f, 4.6f}, {6.7f, 3.4f}, {8.4f, 2.6f},
                  {10.4f, 2}, {12.6f, 1.6f}, {10.5f, 2.6f}, {8.8f, 3.7f}, {7.4f, 4.9f}, {6.4f, 6.3f},
                  {5.7f, 7.7f}, {5.4f, 9.4f}, {5.5f, 11.1f}, {5.9f, 13}, {6.6f, 14.5f}, {7.6f, 15.8f},
                  {8.8f, 16.8f}, {10.3f, 17.4f}, {11.8f, 17.8f}, {13.5f, 17.8f}, {15.3f, 17.5f},
                  {17, 16.9f}, {18.7f, 15.9f}, {20.3f, 14.5f}},
                 0x9270f9);
            path({{20.7f, 9.1f}, {20.1f, 11.2f}, {19.1f, 13}, {17.9f, 14.3f}, {16.5f, 15.3f}, {15, 16},
                  {13.5f, 16.2f}, {12, 16.1f}, {10.6f, 15.6f}, {9.5f, 14.7f}, {8.6f, 13.5f}, {8, 11.9f},
                  {7.9f, 10.1f}, {8.4f, 8.6f}, {9.4f, 7.3f}, {10.8f, 6.4f}, {12.4f, 6}, {14.1f, 6.1f},
                  {15.8f, 6.9f}, {16.9f, 8.2f}, {17.2f, 9.8f}, {16.7f, 11.2f}, {15.5f, 12.3f},
                  {15.7f, 10.6f}, {15, 9.4f}, {13.9f, 8.7f}, {12.7f, 8.6f}, {11.6f, 9.2f}, {11, 10.6f},
                  {11.1f, 11.9f}, {11.8f, 12.8f}, {12.9f, 13.5f}, {14.3f, 13.7f}, {15.9f, 13.4f},
                  {17.6f, 12.6f}, {19.2f, 11.2f}},
                 col);
            break;
        case Arch:
            path({{12, 1},
                  {9, 8},
                  {11, 10},
                  {8.5, 9},
                  {2, 22},
                  {7.5, 19},
                  {9.5, 18.5},
                  {10, 15},
                  {11, 13.5},
                  {12, 13},
                  {13, 13.5},
                  {14, 15},
                  {14.5, 18.5},
                  {22, 22},
                  {19, 17},
                  {16, 15},
                  {18, 15.5},
                  {14, 6}},
                 col);
            break;
        case Debian:
            path({{14, 22.5f}, {10, 21}, {6, 17.4f}, {3.8f, 13}, {3.4f, 8.5f}, {5.4f, 4.4f},
                  {9.2f, 1.8f}, {14, 1.3f}, {18, 3}, {20.6f, 6.6f}, {20.2f, 10.8f},
                  {17.6f, 14.3f}, {14.2f, 15.4f}, {10.6f, 14.2f}, {9, 11.2f}, {9.8f, 8.4f},
                  {11.8f, 7.3f}, {10.7f, 9.5f}, {11.4f, 11.8f}, {14, 13}, {16.4f, 12.2f},
                  {18.1f, 9.2f}, {17.6f, 6.3f}, {14.5f, 4.1f}, {10.6f, 4.1f}, {7.5f, 6.2f},
                  {6.1f, 10.5f}, {7.2f, 15.1f}, {10.3f, 19.5f}}, col);
            break;
        case Minus:
            l({{5, 12}, {19, 12}});
            break;
        case Maximize:
            box(5, 5, 14, 14, 1);
            break;
        case Restore:
            box(4, 8, 12, 12, 1);
            l({{8, 8}, {8, 4}, {20, 4}, {20, 16}, {16, 16}});
            break;
        case Flask:
            l({{8, 3}, {16, 3}});
            l({{9, 3}, {9, 10}, {3, 20}, {4, 21}, {20, 21}, {21, 20}, {15, 10}, {15, 3}});
            l({{7, 14}, {17, 14}});
            break;
        case Pause:
            l({{8, 5}, {8, 19}});
            l({{16, 5}, {16, 19}});
            break;
        case Play:
            l({{6, 4}, {20, 12}, {6, 20}, {6, 4}});
            break;
        default:
            break;
        }
        endIcon(save);
    }
    void stars(RegionF dest);
    void planet(int id, float x, float y, float size);
    void chart(int n, float x, float y, float w, float h, Color color);
};
