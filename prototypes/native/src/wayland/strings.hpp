#pragma once
#include <glib.h>
#include <string>

// Arch x86-64 uses a Unicode scalar per wchar_t. Keep UTF-8 at OS boundaries.
inline std::string utf8(const std::wstring &text) {
    std::string result;
    char encoded[6];
    for (auto ch : text)
        result.append(encoded, g_unichar_to_utf8(g_unichar_validate(ch) ? ch : 0xfffd, encoded));
    return result;
}
inline std::wstring wide(const std::string &s) {
    std::wstring result;
    for (auto p = s.data(), end = p + s.size(); p < end;) {
        auto ch = g_utf8_get_char_validated(p, end - p);
        if (ch == gunichar(-1) || ch == gunichar(-2)) {
            result += wchar_t(0xfffd);
            ++p;
        } else {
            result += wchar_t(ch);
            p = g_utf8_next_char(p);
        }
    }
    return result;
}
