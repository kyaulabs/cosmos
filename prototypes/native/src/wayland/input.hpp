#pragma once
#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-keysyms.h>

// Move between word starts. Treat punctuation as a separate run so hostnames,
// file paths and service lists can be edited one component at a time.
inline size_t wordBoundary(const wstring &s, size_t pos, bool right) {
    auto isWord = [](wchar_t ch) {
        return ch == L'_' || g_unichar_isalnum(ch) || g_unichar_ismark(ch);
    };
    if (right) {
        if (pos < s.size() && !g_unichar_isspace(s[pos])) {
            bool word = isWord(s[pos]);
            while (pos < s.size() && !g_unichar_isspace(s[pos]) && isWord(s[pos]) == word)
                ++pos;
        }
        while (pos < s.size() && g_unichar_isspace(s[pos]))
            ++pos;
    } else {
        while (pos && g_unichar_isspace(s[pos - 1]))
            --pos;
        if (pos) {
            bool word = isWord(s[pos - 1]);
            while (pos && !g_unichar_isspace(s[pos - 1]) && isWord(s[pos - 1]) == word)
                --pos;
        }
    }
    return pos;
}

inline void App::key(uint32_t key, bool control, bool shift, const wstring &chars) {
    repaint();
    if (key == XKB_KEY_Escape) {
        if (menu)
            menu = false;
        else if (overlay != Closed)
            close();
        else if (reportId)
            showReport(0);
        else {
            editing = -1;
            setInput(0, L"");
        }
        return;
    }
    if ((key == XKB_KEY_Tab || key == XKB_KEY_ISO_Left_Tab) && !hits.empty()) {
        for (size_t i = 0; i < hits.size(); i++)
            if (editing >= 0 && hits[i].edit == editing)
                focus = int(i);
        int n = int(hits.size());
        if (focus < 0 && shift)
            focus = 0;
        focus = (n + focus + (shift ? -1 : 1)) % n;
        editing = -1;
        keyboard = true;
        if (hits[focus].edit >= 0)
            invoke(focus);
        return;
    }
    if (key == XKB_KEY_Return || key == XKB_KEY_KP_Enter || (key == XKB_KEY_space && editing < 0)) {
        if (editing < 0 && keyboard && focus >= 0)
            invoke(focus);
        else if (overlay == ServerForm)
            saveHost();
        else if (overlay == GroupForm)
            saveGroup();
        else if (overlay == ProfileForm)
            saveProfile();
        else if (overlay == ReportPolicy)
            applyPolicy();
        else if (overlay == InventoryTransfer)
            transferServers();
        else if (overlay == SharingOptions)
            saveSharing();
        else if (overlay == Closed && page == Preferences)
            checkPath(true);
        return;
    }
    if (control && key == XKB_KEY_f && overlay == Closed && page != Preferences &&
        (page != Security || (reportId && (reportTab == 0 || reportTab == 2)))) {
        edit(0);
        return;
    }
    if (control && key == XKB_KEY_n && overlay == Closed) {
        hostForm();
        return;
    }
    if (key == XKB_KEY_F5 && overlay == Closed) {
        page == Security ? checkSecurity() : refresh();
        return;
    }
    if (editing < 0) {
        int &pos = detailScrolling() ? detailScroll : scroll;
        if (key == XKB_KEY_Up)
            --pos;
        if (key == XKB_KEY_Down)
            ++pos;
        if (key == XKB_KEY_Page_Up)
            pos -= 7;
        if (key == XKB_KEY_Page_Down)
            pos += 7;
        if (key == XKB_KEY_Home)
            pos = 0;
        if (key == XKB_KEY_End)
            pos = 100000;
        return;
    }
    auto &s = inputs[editing].value;
    if (control && key == XKB_KEY_a) {
        anchor = 0;
        caret = s.size();
        return;
    }
    if (key == XKB_KEY_Left || key == XKB_KEY_Right || key == XKB_KEY_Home || key == XKB_KEY_End) {
        if (key == XKB_KEY_Home)
            caret = 0;
        if (key == XKB_KEY_End)
            caret = s.size();
        if (key == XKB_KEY_Left && caret)
            caret = control ? wordBoundary(s, caret, false) : caret - 1;
        if (key == XKB_KEY_Right && caret < s.size())
            caret = control ? wordBoundary(s, caret, true) : caret + 1;
        if (!shift)
            anchor = caret;
        return;
    }
    auto first = min(anchor, caret), last = max(anchor, caret);
    wstring insert;
    if (key == XKB_KEY_BackSpace) {
        if (first == last && first)
            --first;
    } else if (key == XKB_KEY_Delete) {
        if (first == last && last < s.size())
            ++last;
    } else if (!control && !chars.empty()) {
        for (auto ch : chars)
            if (ch >= 32 && ch != 127)
                insert += ch;
        if (insert.empty())
            return;
    } else
        return;
    size_t limit = editing == 6 ? 4095 : editing == 5 ? 2000 : 512;
    if (s.size() - (last - first) + insert.size() > limit)
        return;
    s.replace(first, last - first, insert);
    caret = anchor = first + insert.size();
    if (editing == 0)
        scroll = 0;
    if (editing == 6)
        pathInfo.clear();
    problem.clear();
}

struct Keys {
    App &app;
    xkb_context *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    xkb_keymap *map = nullptr;
    xkb_state *state = nullptr;
    uint32_t repeat = 0;
    Tick next = 0;
    int interval = 35, delay = 450;
    ~Keys() {
        xkb_state_unref(state);
        xkb_keymap_unref(map);
        xkb_context_unref(context);
    }
    void load(uint32_t format, int fd, uint32_t size) {
        repeat = 0;
        if (format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && size && context) {
            void *p = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
            if (p != MAP_FAILED) {
                auto fresh =
                    xkb_keymap_new_from_buffer(context, static_cast<char *>(p), size - 1,
                                               XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
                munmap(p, size);
                if (fresh) {
                    xkb_state_unref(state);
                    xkb_keymap_unref(map);
                    map = fresh;
                    state = xkb_state_new(map);
                }
            }
        }
        close(fd);
    }
    bool ctrl() const {
        return state &&
               xkb_state_mod_name_is_active(state, XKB_MOD_NAME_CTRL, XKB_STATE_MODS_EFFECTIVE) > 0;
    }
    void press(uint32_t code) {
        if (!state)
            return;
        char text[128]{};
        xkb_state_key_get_utf8(state, code, text, sizeof text);
        bool shift = xkb_state_mod_name_is_active(state, XKB_MOD_NAME_SHIFT, XKB_STATE_MODS_EFFECTIVE) > 0;
        app.key(xkb_state_key_get_one_sym(state, code), ctrl(), shift, wide(text));
    }
    void tick() {
        if (repeat && now() >= next) {
            press(repeat);
            next = now() + interval;
        }
    }
};
