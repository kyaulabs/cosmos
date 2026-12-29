#pragma once
namespace hardware {
inline wstring size(uint64_t kib, bool compact = false) {
    static constexpr const wchar_t *shortUnits[] = {L"KB", L"MB", L"GB", L"TB", L"PB"};
    static constexpr const wchar_t *units[] = {L" KiB", L" MiB", L" GiB", L" TiB", L" PiB"};
    double n = double(kib);
    int i = 0;
    while (n >= 1024 && i < 4) {
        n /= 1024;
        ++i;
    }
    auto tenths = uint64_t(std::round(n * 10));
    return to_wstring(tenths / 10) + (tenths % 10 ? L"." + to_wstring(tenths % 10) : L"") +
           (compact ? shortUnits[i] : units[i]);
}
inline wstring count(int n) { return n ? to_wstring(n) : L"—"; }

inline wstring summary(const Hardware &hw, bool guest) {
    auto capacity = [](uint64_t kib) -> wstring { return kib ? size(kib, true) : L"—"; };
    auto cpus = count(hw.threads) + (guest ? L" vCPU" : L" logical CPU");
    if (hw.threads != 1)
        cpus += L"s";
    return cpus + L" • " + capacity(hw.ram) + L" RAM • " + capacity(hw.diskSize()) + L" HD";
}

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
struct Topology {
    bool guest = false;
    std::array<int, 3> values{};
};

inline Topology topology(const Fleet &fleet, const Host &h) {
    const auto &hw = h.hardware;
    bool guest = h.evidence.get(L"guest") == L"vm";
    for (const auto &group : fleet.groups) {
        if (!h.inGroup(group.id))
            continue;
        auto name = lower(group.name);
        if (name == L"bare metal" || name == L"baremetal") {
            guest = false;
            break;
        }
        if (name == L"virtual machines" || name == L"vm")
            guest = true;
    }
    if (!guest)
        return {false, {hw.sockets, hw.cores, hw.threads}};
    // Guest layouts come directly from lscpu. Totals alone cannot describe the topology.
    auto reported = [&](const wchar_t *key, int missing = 0) {
        auto value = h.evidence.get(key);
        return value.size() <= 7 && monitor::digits(value) ? std::stoi(value) : missing;
    };
    return {true, {reported(L"sockets", hw.sockets), reported(L"coresPerSocket"), reported(L"threadsPerCore")}};
}

inline bool less(const Hardware &a, const Hardware &b, int column) {
    switch (column) {
    case 1: return lower(a.cpu) < lower(b.cpu);
    case 5: return a.ram < b.ram;
    case 6: return a.disks.size() < b.disks.size();
    default: return a.diskSize() < b.diskSize();
    }
}

// Columns start at the minimum window width. Share extra space mostly
// between the processor name and the list of physical disk sizes.
inline std::array<float, 9> columns(float width) {
    float extra = width - 610;
    return {0, 122 + extra * .12f, 262 + extra * .49f, 317 + extra * .54f,
            361 + extra * .59f, 418 + extra * .64f, 482 + extra * .69f,
            526 + extra * .8f, width};
}

// A disk group is a single item, including its multiplier and unit.
inline vector<wstring> wrap(Drawing &d, const vector<wstring> &items, float width, int font,
                            int rows, bool disks = false) {
    vector<wstring> lines;
    size_t first = 0;
    for (size_t i = 0; i < items.size(); ++i) {
        if (!lines.empty()) {
            auto joined = lines.back() + (disks ? L" · " : L" ") + items[i];
            if (d.measure(joined, font, disks ? 400 : 500) + 2 <= width) {
                lines.back() = std::move(joined);
                continue;
            }
        }
        if (int(lines.size()) == rows) {
            if (disks)
                lines.back() = L"+" + to_wstring(items.size() - first) + L" more sizes";
            else
                lines.back() += L" …";
            break;
        }
        first = i;
        lines.push_back(items[i]);
    }
    return lines;
}

inline vector<wstring> diskLines(Drawing &d, const Hardware &hw, float width, int rows) {
    vector<wstring> items;
    for (auto [kib, n] : diskSizes(hw))
        items.push_back((n > 1 ? to_wstring(n) + L"× " : L"") + size(kib));
    return wrap(d, items, width, 12, rows, true);
}

inline void row(App &app, const Host &h, const Topology &layout, float left,
                const std::array<float, 9> &col, float m, wstring &hint) {
    const auto &hw = h.hardware;
    float u = col[8];
    int rows = u < 770 ? 3 : 2;
    Color c = h.online() ? white : muted;
    app.avatar(h.art, left + 16, m, 36);
    app.text(h.name, left + 43, m - 22, col[1] - 49, 23, 15, white, 600);
    app.circle(left + 47, m + 11, 3.5f, h.tint());
    app.text(h.status(), left + 58, m + 1, col[1] - 62, 20, 12, h.tint());

    int font = u < 850 ? 13 : 14;
    float x = left + col[1], width = col[2] - col[1] - 10;
    bool fits = app.measure(hw.cpu, font, 500) + 2 <= width;
    vector<wstring> cpu;
    if (!fits)
        cpu = wrap(app, split(hw.cpu, L' '), width, font, rows);
    if (cpu.empty())
        cpu.push_back(hw.cpu.empty() ? L"—" : hw.cpu);
    float y = m - 9.f * (cpu.size() + 1);
    for (const auto &part : cpu) {
        app.text(part, x, y, width, 18, float(font), c, 500);
        y += 18;
    }
    auto checked = h.checkStamp(L"hardware", h.lastGood);
    auto stamp = checked ? age(checked) : L"Awaiting a check";
    if (!h.online() && checked)
        stamp = L"Last known · " + stamp;
    app.text(stamp, x, y, width, 18, 12, muted);
    if (!fits && app.hot(at(x, y - 18.f * cpu.size(), width, 18.f * cpu.size())))
        hint = hw.cpu;

    for (int i = 2; i < 5; ++i)
        app.text(count(layout.values[i - 2]), left + col[i], m - 14, col[i + 1] - col[i], 28, 15, c, 500);
    bool narrow = u < 770 && hw.disks.size() > 1;
    float noteX = narrow ? col[5] + 18 : col[6];
    float space = u - noteX - 16;
    vector<wstring> notes;
    if (hw.disks.size() > 1)
        notes = diskLines(app, hw, space, rows);
    float center = m - 9.f * notes.size();
    app.text(hw.ram ? size(hw.ram) : L"—", left + col[5], (narrow ? center : m) - 14,
             col[6] - col[5], 28, float(font), c, 500);
    app.text(count(int(hw.disks.size())), left + col[6], center - 14, col[7] - col[6], 28, 15, c, 500);
    auto disk = hw.diskSize();
    app.text(disk ? size(disk) : L"—", left + col[7], center - 14, u - col[7] - 16, 28, float(font), c, 500);
    if (narrow)
        app.icon(Database, left + col[5] + 6, center + 19, 14, muted);
    for (const auto &note : notes) {
        app.text(note, left + noteX, center + 11, space, 17, 12, muted);
        center += 17;
    }
}
} // namespace hardware

inline void App::hardwarePanel(const Host &h, float top, float bottom) {
    using namespace hardware;
    const auto &hw = h.hardware;
    float x = railW + margin, w = W - margin - x;
    bool compactView = H < 800;
    auto layout = topology(fleet(), h);
    float bar = top - (compactView ? 2.f : 4.f), right = x + w;
    icon(layout.guest ? Cube : Chip, x + 10, bar + 16, 17, layout.guest ? mint : purple);
    text(hardware::summary(hw, layout.guest), x + 28, bar, w - 326, 32, 13, body);
    text(L"Last check   " + age(h.checkStamp(L"hardware", h.lastGood)),
         right - 286, bar, 150, 32, 13, muted, 500, End);
    checkButton(h, L"hardware", right - 120, bar);
    top += 39;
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
    const wchar_t *guestLabels[] = {L"Virtual sockets", L"Cores per socket", L"Threads per core"};
    for (int i = 0; i < 3; ++i) {
        float left = x + 22 + i * (cpu - 28) / 3;
        if (i)
            line(left - 18, top + 55, left - 18, top + height - 21, border);
        text(layout.guest ? guestLabels[i] : labels[i], left, top + 49, 136, 25, 14, muted);
        text(count(layout.values[i]), left, top + 74, 136, 41, 25, white, 600);
    }
    card(rx, top, ram, height, Layers, L"Memory");
    text(hw.ram ? size(hw.ram) : L"—", rx + 20, top + 45, ram - 40, 36, 23, white, 600);
    text(hw.memoryKnown ? size(hw.available) + L" available" : L"Usage unavailable", rx + 20,
         top + 77, ram - 40, 24, 14, body);
    meter(*this, rx + 20, top + height - 21, ram - 40,
          hw.memoryKnown && hw.ram ? int(100 * (hw.ram - hw.available) / hw.ram) : 0, purple);
    float y = top + height + gap, end = bottom;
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
}
