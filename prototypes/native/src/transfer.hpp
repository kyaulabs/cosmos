#pragma once
#include "profile.hpp"
#ifdef _WIN32
#include <bcrypt.h>
#else
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

namespace transfer {
using Bytes = vector<uint8_t>;
constexpr char magic[] = "COSMOS-SERVERS/1\n";
constexpr size_t prefix = sizeof(magic) - 1;
constexpr int rounds = 600000, saltSize = 16, nonceSize = 12, tagSize = 16;
constexpr size_t header = prefix + saltSize + nonceSize + tagSize;

inline void clear(void *p, size_t n) {
#ifdef _WIN32
    SecureZeroMemory(p, n);
#else
    OPENSSL_cleanse(p, n);
#endif
}
template <class T> struct Wipe {
    T &value;
    ~Wipe() {
        if (!value.empty())
            clear(value.data(), value.size() * sizeof(value[0]));
    }
};

// File order: version marker, random salt, random GCM nonce, tag, ciphertext.
// Only authenticated plaintext reaches the inventory decoder.
inline bool crypt(bool encrypt, const wstring &password, Bytes &file, Bytes &plain) {
    auto secret = profile::encodeText(password);
    Wipe wipePassword{secret};
    if (secret.empty() || secret.size() > 2048 || file.size() <= header || file.size() > profile::maxBytes)
        return false;
    auto salt = file.data() + prefix, nonce = salt + saltSize, tag = nonce + nonceSize;
    int size = int(file.size() - header);
    if (!encrypt)
        plain.resize(size);
    auto input = encrypt ? plain.data() : file.data() + header;
    auto output = encrypt ? file.data() + header : plain.data();
    std::array<uint8_t, 32> key{};
    Wipe wipeKey{key};
#ifdef _WIN32
    if (encrypt && BCryptGenRandom(nullptr, salt, saltSize + nonceSize, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        return false;
    BCRYPT_ALG_HANDLE hash = nullptr, aes = nullptr;
    BCRYPT_KEY_HANDLE handle = nullptr;
    bool ok = BCryptOpenAlgorithmProvider(&hash, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) >= 0 &&
              BCryptDeriveKeyPBKDF2(hash, reinterpret_cast<PUCHAR>(secret.data()), ULONG(secret.size()),
                                    salt, saltSize, rounds, key.data(), ULONG(key.size()), 0) >= 0 &&
              BCryptOpenAlgorithmProvider(&aes, BCRYPT_AES_ALGORITHM, nullptr, 0) >= 0 &&
              BCryptSetProperty(aes, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_GCM,
                                sizeof(BCRYPT_CHAIN_MODE_GCM), 0) >= 0 &&
              BCryptGenerateSymmetricKey(aes, &handle, nullptr, 0, key.data(), ULONG(key.size()), 0) >= 0;
    if (ok) {
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
        BCRYPT_INIT_AUTH_MODE_INFO(info);
        info.pbNonce = nonce;
        info.cbNonce = nonceSize;
        info.pbTag = tag;
        info.cbTag = tagSize;
        ULONG used = 0;
        auto transform = encrypt ? BCryptEncrypt : BCryptDecrypt;
        ok = transform(handle, input, size, &info, nullptr, 0, output, size, &used, 0) >= 0 && used == ULONG(size);
    }
    if (handle)
        BCryptDestroyKey(handle);
    if (aes)
        BCryptCloseAlgorithmProvider(aes, 0);
    if (hash)
        BCryptCloseAlgorithmProvider(hash, 0);
    return ok;
#else
    if (encrypt && RAND_bytes(salt, saltSize + nonceSize) != 1)
        return false;
    int used = 0, tail = 0;
    unsigned char finalBlock[EVP_MAX_BLOCK_LENGTH];
    std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> ctx(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    return ctx && PKCS5_PBKDF2_HMAC(secret.data(), int(secret.size()), salt, saltSize, rounds,
                                     EVP_sha256(), int(key.size()), key.data()) == 1 &&
           EVP_CipherInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, key.data(), nonce, encrypt) == 1 &&
           EVP_CipherUpdate(ctx.get(), output, &used, input, size) == 1 && used == size &&
           (encrypt || EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_TAG, tagSize, tag) == 1) &&
           EVP_CipherFinal_ex(ctx.get(), finalBlock, &tail) == 1 && tail == 0 &&
           (!encrypt || EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_GET_TAG, tagSize, tag) == 1);
#endif
}

inline Bytes seal(const Fleet &servers, const wstring &password) {
    if (servers.hosts.empty())
        return {};
    Fleet inventory;
    inventory.nextGroup = servers.nextGroup;
    inventory.nextHost = servers.nextHost;
    inventory.groups.clear();
    for (auto &g : servers.groups)
        if (std::any_of(servers.hosts.begin(), servers.hosts.end(), [&](auto &h) { return h.groups.contains(g.id); }))
            inventory.groups.push_back(g);
    for (const auto &server : servers.hosts) {
        Host h;
        h.id = server.id;
        h.art = server.art;
        h.name = server.name;
        h.address = server.address;
        h.wireguard = server.wireguard;
        h.user = server.user;
        h.port = server.port;
        h.aurHelper = server.aurHelper;
        h.watch = server.watch;
        h.groups = server.groups;
        h.paused = true;
        inventory.hosts.push_back(std::move(h));
    }
    profile::Writer writer;
    writer.portable = true;
    writer.fleet(inventory, true, true);
    Wipe wipe{writer.bytes};
    Bytes file(header + writer.bytes.size());
    memcpy(file.data(), magic, prefix);
    if (!crypt(true, password, file, writer.bytes))
        return {};
    return file;
}

inline Fleet open(Bytes &file, const wstring &password) {
    Bytes plain;
    Wipe wipe{plain};
    if (file.size() <= header || memcmp(file.data(), magic, prefix) || !crypt(false, password, file, plain))
        return {};
    try {
        profile::Reader reader{plain, true};
        auto result = reader.fleet(3);
        if (reader.bytes.empty())
            return result;
    } catch (profile::Invalid) {
    }
    return {};
}

// Build a candidate before saving. A capacity error leaves the destination untouched.
inline int merge(Fleet &destination, const Fleet &source) {
    Fleet next = destination;
    int count = 0;
    for (auto h : source.hosts) {
        h.id = next.nextHost;
        if (!validate(h, next).empty())
            continue;
        if (next.hosts.size() >= profile::maxHosts || next.nextHost >= profile::maxId)
            return -1;
        std::set<int> memberships;
        for (const auto &group : source.groups) {
            if (!h.groups.contains(group.id))
                continue;
            auto existing = std::find_if(next.groups.begin(), next.groups.end(), [&](auto &g) {
                return lower(g.name) == lower(group.name);
            });
            if (existing != next.groups.end())
                memberships.insert(existing->id);
            else {
                if (next.groups.size() >= 8 || next.nextGroup >= profile::maxId)
                    return -1;
                memberships.insert(next.nextGroup);
                next.groups.push_back({next.nextGroup++, group.name, group.icon});
            }
        }
        h.groups = std::move(memberships);
        h.paused = true;
        next.hosts.push_back(std::move(h));
        ++next.nextHost;
        ++count;
    }
    if (count)
        destination = std::move(next);
    return count;
}

inline wstring expand(wstring path) {
    if (path.starts_with(L"~/")) {
#ifdef _WIN32
        PWSTR home = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &home)))
            return {};
        path = wstring(home) + path.substr(1);
        CoTaskMemFree(home);
#else
        if (!getenv("HOME"))
            return {};
        path = wide(getenv("HOME")) + path.substr(1);
#endif
    }
#ifdef _WIN32
    std::replace(path.begin(), path.end(), L'/', L'\\');
    if (path.size() < 4 || path[1] != L':' || path[2] != L'\\' || path.find(L':', 2) != wstring::npos)
        return {};
#else
    if (path.empty() || path.front() != L'/')
        return {};
#endif
    return path.ends_with(L".cosmosx") ? path : L"";
}

inline bool writeFile(const wstring &path, const Bytes &data) {
    if (data.empty())
        return false;
#ifdef _WIN32
    monitor::Handle out(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                    FILE_ATTRIBUTE_NOT_CONTENT_INDEXED, nullptr));
    DWORD n = 0;
    return out.h != INVALID_HANDLE_VALUE && WriteFile(out.h, data.data(), DWORD(data.size()), &n, nullptr) &&
           n == data.size() && FlushFileBuffers(out.h);
#else
    auto fd = ::open(utf8(path).c_str(), O_WRONLY | O_CLOEXEC | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    if (fd < 0)
        return false;
    bool ok = write(fd, data.data(), data.size()) == ssize_t(data.size()) && !fsync(fd);
    return !close(fd) && ok;
#endif
}

inline Bytes readFile(const wstring &path) {
    Bytes data;
#ifdef _WIN32
    monitor::Handle in(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                   FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    if (in.h == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(in.h, &info) ||
        (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) || info.nFileSizeHigh ||
        info.nFileSizeLow > profile::maxBytes)
        return {};
    data.resize(info.nFileSizeLow);
    DWORD n = 0;
    if (!ReadFile(in.h, data.data(), DWORD(data.size()), &n, nullptr) || n != data.size())
        return {};
#else
    auto fd = ::open(utf8(path).c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0)
        return {};
    struct stat info{};
    if (!fstat(fd, &info) && S_ISREG(info.st_mode) && info.st_size > 0 && info.st_size <= off_t(profile::maxBytes)) {
        data.resize(info.st_size);
        if (read(fd, data.data(), data.size()) != info.st_size)
            data.clear();
    }
    close(fd);
#endif
    return data;
}
} // namespace transfer
