#pragma once
namespace hardware {
inline wstring size(uint64_t kib) {
    static constexpr const wchar_t *units[] = {L" KiB", L" MiB", L" GiB", L" TiB", L" PiB"};
    double n = double(kib);
    int i = 0;
    while (n >= 1024 && i < 4) {
        n /= 1024;
        ++i;
    }
    auto tenths = uint64_t(std::round(n * 10));
    return to_wstring(tenths / 10) + (tenths % 10 ? L"." + to_wstring(tenths % 10) : L"") + units[i];
}
inline wstring count(int n) { return n ? to_wstring(n) : L"—"; }

inline void meter(App &app, float x, float y, float width, int percent, Color c) {
    app.fill(at(x, y, width, 5), 0x303448, 3);
    if (percent)
        app.fill(at(x, y, max(3.f, width * percent / 100), 5), c, 3);
}
inline Color usage(int pct) { return pct >= 95 ? pink : pct >= 85 ? gold : mint; }

inline std::map<uint64_t, int> diskSizes(const Hardware &hw) {
    std::map<uint64_t, int> sizes;
    for (auto n : hw.disks)
        ++sizes[n];
    return sizes;
}
inline bool less(const Hardware &a, const Hardware &b, int column) {
    switch (column) {
    case 1: return lower(a.cpu) < lower(b.cpu);
    case 2: return a.sockets < b.sockets;
    case 3: return a.cores < b.cores;
    case 4: return a.threads < b.threads;
    case 5: return a.ram < b.ram;
    case 6: return a.disks.size() < b.disks.size();
    default: return a.diskSize() < b.diskSize();
    }
}

inline void row(App &app, const Host &h, float left, float u, float m) {
    const auto &hw = h.hardware;
    auto col = [&](float f) { return left + u * f; };
    auto disk = hw.diskSize();
    Color c = h.online() ? white : muted;
    app.avatar(h.art, left + 16, m, 36);
    app.text(h.name, left + 43, m - 22, .195f * u - 49, 23, 15, white, 600);
    app.circle(left + 47, m + 11, 3.5f, h.tint());
    app.text(h.status(), left + 58, m + 1, .195f * u - 62, 20, 12, h.tint());
    app.text(hw.cpu.empty() ? L"—" : hw.cpu, col(.195f), m - 21, .211f * u, 23, 14, c, 500);
    auto stamp = h.lastGood ? age(h.lastGood) : L"Awaiting a check";
    if (!h.online() && h.lastGood)
        stamp = L"Last known · " + stamp;
    app.text(stamp,
             col(.195f), m, .211f * u, 22, 12, muted);
    app.text(count(hw.sockets), col(.42f), m - 14, .082f * u, 28, 15, c, 500);
    app.text(count(hw.cores), col(.502f), m - 14, .075f * u, 28, 15, c, 500);
    app.text(count(hw.threads), col(.577f), m - 14, .083f * u, 28, 15, c, 500);
    app.text(hw.ram ? size(hw.ram) : L"—", col(.66f), m - 14, .103f * u, 28, 14, c, 500);
    bool many = hw.disks.size() > 1;
    float center = m - (many ? 10 : 0);
    app.text(count(int(hw.disks.size())), col(.765f), center - 14, .08f * u, 28, 15, c, 500);
    app.text(disk ? size(disk) : L"—", col(.845f), center - 14, .155f * u - 18, 28, 14, c, 500);
    if (many) {
        wstring note;
        for (auto [kib, n] : diskSizes(hw)) {
            if (!note.empty())
                note += L"  ·  ";
            note += (n > 1 ? to_wstring(n) + L" × " : L"") + size(kib);
        }
        app.text(note, col(.765f), m, .235f * u - 19, 22, 12, muted);
    }
}
} // namespace hardware

inline void App::hardwarePanel(const Host &h, float top, float bottom) {
    using namespace hardware;
    const auto &hw = h.hardware;
    float x = railW + margin, w = W - margin - x;
    bool compactView = H < 800;
    float height = compactView ? 128.f : 151.f, gap = 16;
    auto card = [&](float left, float y, float width, float high, Icon glyph, const wstring &title) {
        fill(at(left, y, width, high), panel, 12);
        outline(at(left, y, width, high), border, 12);
        icon(glyph, left + 27, y + 26, 19, purple);
        text(title, left + 46, y + 6, width - 60, 40, 17, white, 600);
    };
    float cpu = floorf((w - gap) * .6f), ram = w - cpu - gap, rx = x + cpu + gap;
    card(x, top, cpu, height, Chip, hw.cpu.empty() ? L"CPU model unavailable" : hw.cpu);
    const wchar_t *labels[] = {L"CPU sockets", L"Total cores", L"Logical CPUs"};
    const int values[] = {hw.sockets, hw.cores, hw.threads};
    for (int i = 0; i < 3; ++i) {
        float left = x + 22 + i * (cpu - 28) / 3;
        if (i)
            line(left - 18, top + 55, left - 18, top + height - 21, border);
        text(labels[i], left, top + 49, 136, 25, 14, muted);
        text(count(values[i]), left, top + 74, 136, 41, 25, white, 600);
    }
    card(rx, top, ram, height, Layers, L"Memory");
    text(hw.ram ? size(hw.ram) : L"—", rx + 20, top + 45, ram - 40, 36, 23, white, 600);
    text(hw.memoryKnown ? size(hw.available) + L" available" : L"Usage unavailable", rx + 20,
         top + 77, ram - 40, 24, 14, body);
    meter(*this, rx + 20, top + height - 21, ram - 40,
          hw.memoryKnown && hw.ram ? int(100 * (hw.ram - hw.available) / hw.ram) : 0, purple);
    float y = top + height + gap, end = bottom - 39;
    float leftW = floorf((w - gap) * .32f), mx = x + leftW + gap, mw = w - gap - leftW;
    card(x, y, leftW, end - y, Database, L"Physical disks");
    card(mx, y, mw, end - y, FolderIcon, L"Local filesystems");
    auto space = hw.storage();
    text(hw.disks.empty() ? L"Capacity unavailable" : size(hw.diskSize()) + L" total   ·   " +
         to_wstring(hw.disks.size()) + (hw.disks.size() == 1 ? L" disk" : L" disks"),
         x + 20, y + 46, leftW - 40, 26, 15, body, 500);
    text(space.total ? size(space.used) + L" used of " + size(space.total) + L"   ·   " +
         size(space.available) + L" available" : hw.mounts.empty() ? L"Usage unavailable" : L"Partial results",
         mx + 20, y + 46, mw - 40, 26, 15, body, 500);
    y += 83;
    float rh = compactView ? 47.f : 58.f;
    int rows = max(1, int((end - y - 6) / rh));
    auto sizes = diskSizes(hw);
    limit = max(0, int(max(sizes.size(), hw.mounts.size())) - rows);
    scroll = std::clamp(scroll, 0, limit);
    auto first = [&](size_t n) { return min(scroll, max(0, int(n) - rows)); };
    int slot = -first(sizes.size());
    for (auto [kib, n] : sizes) {
        int i = slot++;
        if (i < 0 || i >= rows)
            continue;
        float t = y + rh * i;
        line(x + 18, t, x + leftW - 18, t, border);
        text(to_wstring(n) + L" × " + size(kib), x + 20, t, leftW - 40, rh, 16, white, 500);
    }
    int start = first(hw.mounts.size());
    for (int j = start; j < min(int(hw.mounts.size()), start + rows); ++j) {
        auto &m = hw.mounts[j];
        auto &d = m.space;
        float t = y + (j - start) * rh, mid = t + rh / 2;
        line(mx + 18, t, mx + mw - 18, t, border);
        text(m.path, mx + 20, mid - 22, mw - 350, 22, 14, white, 600);
        text(m.type, mx + 20, mid, mw - 350, 22, 13, muted);
        text(size(d.used) + L" / " + size(d.total), mx + mw - 330, mid - 23, 164, 24, 14, body, 500);
        text(size(d.available) + L" available", mx + mw - 160, mid - 23, 140, 24, 13, muted, 500, End);
        meter(*this, mx + mw - 330, mid + 8, 254, d.percent(), usage(d.percent()));
        text(to_wstring(d.percent()) + L"%", mx + mw - 73, mid, 53, 22, 13, usage(d.percent()), 600, End);
    }
    if (limit)
        fill(at(W - margin - 6, y + rh * rows * scroll / (rows + limit), 3, rh * rows * rows / (rows + limit)),
             0x535972, 2);
    text(L"Counts reflect online CPUs and whole disks visible to Linux. Virtual machines show guest resources.",
         x + 4, end + 5, w - 8, 30, 13, muted);
}
