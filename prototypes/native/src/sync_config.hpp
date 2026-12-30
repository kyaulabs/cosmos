#pragma once
#include "model.hpp"
namespace sharing {
enum class Role { Standalone, Server, Client };
constexpr int defaultPort = 47826;
struct Config {
    Role role = Role::Standalone;
    wstring address, name, pin, secret;
    int port = defaultPort;
    vector<uint8_t> identity;
    std::map<wstring, wstring> devices;
    bool operator==(const Config &) const = default;
};
inline bool hexString(const wstring &s, size_t size) {
    return s.size() == size && s.find_first_not_of(L"0123456789abcdef") == s.npos;
}
inline bool labelValid(const wstring &s) {
    return s.size() <= 32 && !trim(s).empty() &&
           std::none_of(s.begin(), s.end(), [](wchar_t c) { return c < 32 || c == 127; });
}
inline bool valid(const Config &c) {
    if (c.port < 1 || c.port > 65535 || c.devices.size() > 1024 || c.identity.size() > 32768)
        return false;
    for (const auto &[digest, name] : c.devices)
        if (!hexString(digest,64) || !labelValid(name))
            return false;
    if (c.role == Role::Server)
        return !c.identity.empty() && c.pin.empty() && c.secret.empty() &&
               c.address.size() <= 15 && c.address.find(L':') == wstring::npos && !ipKey(c.address).empty();
    if (c.role == Role::Client)
        return c.address.size() <= 253 && token(c.address,L"._-") && labelValid(c.name) &&
               hexString(c.pin,64) && hexString(c.secret,64) && c.identity.empty() && c.devices.empty();
    return c == Config{};
}
} // namespace sharing
