#pragma once
#include "sync_snapshot.hpp"
#include "transfer.hpp"
#include <optional>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <netdb.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#endif

namespace sharing {
using Bytes = vector<uint8_t>;
inline wstring hexText(std::span<const uint8_t> data) {
    constexpr wchar_t table[] = L"0123456789abcdef";
    wstring out;
    for (auto b : data) {
        out.push_back(table[b >> 4]);
        out.push_back(table[b & 15]);
    }
    return out;
}
inline wstring randomHex(int length) {
    Bytes bytes(length);
#ifdef _WIN32
    if (BCryptGenRandom(nullptr, bytes.data(), ULONG(bytes.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
#else
    if (RAND_bytes(bytes.data(), length) != 1)
#endif
        return {};
    return hexText(bytes);
}
inline wstring digest(std::span<const uint8_t> bytes) {
    uint8_t hash[32];
#ifdef _WIN32
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        return {};
    auto result = BCryptHash(alg, nullptr, 0, const_cast<PUCHAR>(bytes.data()),
                             ULONG(bytes.size()), hash, sizeof(hash));
    BCryptCloseAlgorithmProvider(alg, 0);
    if (result < 0)
#else
    if (EVP_Digest(bytes.data(), bytes.size(), hash, nullptr, EVP_sha256(), nullptr) != 1)
#endif
        return {};
    return hexText(hash);
}
inline wstring deviceHash(const wstring &tokenValue) {
    auto text = profile::encodeText(tokenValue);
    return digest({reinterpret_cast<const uint8_t *>(text.data()),text.size()});
}
// The first three words are the format and sample clock. Ignore that clock
// when comparing views so a quiet server need not resend the same reports.
inline wstring revision(std::span<const uint8_t> data) {
    return data.size() > 12 ? digest(data.subspan(12)) : wstring{};
}
#ifdef _WIN32
using SocketId = SOCKET;
constexpr SocketId invalidSocket = INVALID_SOCKET;
inline bool socketsReady() {
    static bool ok = [] { WSADATA w{}; return WSAStartup(MAKEWORD(2,2), &w) == 0; }();
    return ok;
}
#else
using SocketId = int;
constexpr SocketId invalidSocket = -1;
inline bool socketsReady() { return true; }
#endif
struct Socket {
    SocketId fd;
    explicit Socket(SocketId s) : fd(s) {}
    Socket(const Socket &) = delete;
    ~Socket() {
        if (fd == invalidSocket)
            return;
#ifdef _WIN32
        closesocket(fd);
#else
        ::close(fd);
#endif
    }
    void cancel() const { ::shutdown(fd, 2); }
    bool blocking(bool yes) const {
#ifdef _WIN32
        unsigned long val = !yes;
        return ioctlsocket(fd, FIONBIO, &val) == 0;
#else
        return fcntl(fd, F_SETFL, yes ? 0 : O_NONBLOCK) == 0;
#endif
    }
    bool prepare() const {
#ifdef _WIN32
        DWORD timeout = 4500;
        if (!SetHandleInformation(HANDLE(fd), HANDLE_FLAG_INHERIT, 0))
            return false;
#else
        timeval timeout{4, 500000};
        if (fcntl(fd,F_SETFD,FD_CLOEXEC))
            return false;
#endif
        for (int key : {SO_RCVTIMEO, SO_SNDTIMEO})
            if (setsockopt(fd, SOL_SOCKET, key, reinterpret_cast<const char *>(&timeout), sizeof timeout))
                return false;
        return true;
    }
};
inline std::unique_ptr<Socket> dial(const Config &config) {
    addrinfo hints{}, *addresses = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (!socketsReady() || getaddrinfo(profile::encodeText(config.address).c_str(),
                                      std::to_string(config.port).c_str(), &hints, &addresses))
        return {};
    std::unique_ptr<addrinfo, decltype(&freeaddrinfo)> list(addresses,freeaddrinfo);
    auto deadline = now() + 3800;
    for (auto *a = addresses; a && now() < deadline; a = a->ai_next) {
        auto s = std::make_unique<Socket>(socket(a->ai_family, SOCK_STREAM, IPPROTO_TCP));
        if (s->fd == invalidSocket || !s->prepare() || !s->blocking(false))
            continue;
        if (::connect(s->fd,a->ai_addr,int(a->ai_addrlen))) {
            auto t = now();
            if (t >= deadline)
                break;
#ifdef _WIN32
            if (WSAGetLastError() != WSAEWOULDBLOCK)
                continue;
            WSAPOLLFD p{s->fd, POLLWRNORM, 0};
            int len = sizeof(int);
            if (WSAPoll(&p,1,int(deadline-t)) <= 0)
#else
            if (errno != EINPROGRESS)
                continue;
            pollfd p{s->fd,POLLOUT,0};
            socklen_t len = sizeof(int);
            if (poll(&p,1,int(deadline-t)) <= 0)
#endif
                continue;
            int error = 0;
            if (getsockopt(s->fd, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&error), &len) || error)
                continue;
        }
        if (s->blocking(true))
            return s;
    }
    return {};
}
} // namespace sharing
#ifdef _WIN32
#include "sync_schannel.hpp"
#else
#include "sync_openssl.hpp"
#endif

namespace sharing {
// Each TLS connection carries a single bounded request and response. The receiver
// accepts only a finite list of actions, never command text or client inventory.
struct RefreshRequest {
    int profile = 0, host = 0;
    wstring key;
    int group = 0;
    wstring previous{};
};
struct Request {
    wstring name, invitation, digest;
    RefreshRequest refresh;
};
enum class Status { Ok, Denied, Busy, Unchanged, Unavailable, Offline, PinMismatch, Protocol, Tls };
struct Reply {
    Status status = Status::Offline;
    Bytes data{};
    wstring pin{};
};
constexpr int protocol = 0x43534d01;
inline Bytes requestFrame(const Config &c, const wstring &invitation, const RefreshRequest &refresh) {
    profile::Writer writer;
    writer.portable = true;
    writer.number(protocol);
    writer.string(c.name);
    writer.string(invitation);
    writer.string(c.secret);
    writer.number(refresh.profile);
    writer.number(refresh.host);
    writer.string(refresh.key);
    writer.number(refresh.group + 1);
    writer.string(refresh.previous);
    return std::move(writer.bytes);
}
inline std::optional<Request> parseRequest(std::span<const uint8_t> bytes) {
    profile::Reader in{bytes,true};
    try {
        if (in.number(protocol) != protocol)
            return {};
        Request r;
        r.name = in.string(32);
        r.invitation = in.string(24);
        auto tokenValue = in.string(64);
        if (!labelValid(r.name) || (!r.invitation.empty() && !hexString(r.invitation,24)) ||
            !hexString(tokenValue,64))
            return {};
        r.digest = deviceHash(tokenValue);
        r.refresh = {in.number(profile::maxId), in.number(profile::maxId),
                     in.string(profile::maxCheckKey), in.number(profile::maxId+1)-1};
        r.refresh.previous = in.string(64);
        if (!in.bytes.empty() || r.digest.empty() ||
            (!r.refresh.previous.empty() && !hexString(r.refresh.previous,64)) ||
            (!r.invitation.empty() && !r.refresh.key.empty()))
            return {};
        return r;
    } catch (profile::Invalid) { return {}; }
}
inline bool sendFrame(SecureStream &stream, std::span<const uint8_t> data) {
    uint32_t n = htonl(uint32_t(data.size()));
    return stream.sendAll({reinterpret_cast<const uint8_t *>(&n),sizeof n}) && stream.sendAll(data);
}
inline bool receiveFrame(SecureStream &stream, Bytes &bytes, size_t limit) {
    uint32_t n = 0;
    if (!stream.receiveAll({reinterpret_cast<uint8_t *>(&n),sizeof n}) || ntohl(n) > limit || !n)
        return false;
    bytes.resize(ntohl(n));
    return stream.receiveAll(bytes);
}
inline Reply fetch(Config c, wstring invitation, RefreshRequest refresh) {
    auto socket = dial(c);
    if (!socket)
        return {};
    SecureStream stream(socket->fd);
    if (!stream.handshake(nullptr))
        return {Status::Tls};
    auto pin = stream.fingerprint();
    // Pair using the first 128 bits from the out-of-band code. Every subsequent
    // connection requires the full original SHA-256 fingerprint.
    if (!hexString(pin,64) || (!invitation.empty() ? c.pin != pin.substr(0,32) : c.pin != pin))
        return {Status::PinMismatch};
    auto bytes = requestFrame(c, invitation, refresh);
    transfer::Wipe wipe{bytes};
    uint8_t status = 0;
    if (!sendFrame(stream, bytes) || !stream.receiveAll({&status,1}) || status > uint8_t(Status::Unavailable))
        return {Status::Protocol};
    Reply result{Status(status),{},pin};
    if (result.status == Status::Ok && !receiveFrame(stream, result.data, profile::maxBytes))
        return {Status::Protocol};
    return result;
}
class Server {
    struct Job {
        Socket peer;
        Tick started = now();
        std::atomic<bool> ready{false};
        Request request;
        std::promise<Reply> answer;
        std::future<void> thread;
        explicit Job(SocketId fd) : peer(fd) {}
        void serve(Identity &identity) {
            SecureStream stream(peer.fd);
            Bytes data;
            transfer::Wipe wipe{data};
            if (!stream.handshake(&identity) || !receiveFrame(stream, data, 1024))
                return;
            auto r = parseRequest(data);
            if (!r)
                return;
            request = std::move(*r);
            auto result = answer.get_future();
            ready = true;
            if (result.wait_for(std::chrono::seconds(5)) != std::future_status::ready)
                return;
            auto response = result.get();
            uint8_t status = uint8_t(response.status);
            if (stream.sendAll({&status,1}) && response.status == Status::Ok)
                sendFrame(stream,response.data);
        }
    };
    std::unique_ptr<Socket> listener;
    std::unique_ptr<Identity> identity;
    vector<std::unique_ptr<Job>> jobs;
public:
    ~Server() { stop(); }
    bool listening() const { return bool(listener); }
    wstring fingerprint() const { return identity ? identity->fingerprint() : L""; }
    bool start(Config &c) {
        stop();
        if (!socketsReady())
            return false;
        auto sock = std::make_unique<Socket>(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));
        if (sock->fd == invalidSocket || !sock->prepare() || !sock->blocking(false))
            return false;
        int yes = 1;
#ifdef _WIN32
        int len = sizeof(sockaddr_in);
        int option = SO_EXCLUSIVEADDRUSE;
#else
        socklen_t len = sizeof(sockaddr_in);
        int option = SO_REUSEADDR;
#endif
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(uint16_t(c.port));
        if (setsockopt(sock->fd,SOL_SOCKET,option,reinterpret_cast<const char *>(&yes),sizeof yes) ||
            inet_pton(AF_INET, profile::encodeText(c.address).c_str(), &addr.sin_addr) != 1 ||
            ::bind(sock->fd, reinterpret_cast<sockaddr *>(&addr), sizeof addr) ||
            getsockname(sock->fd,reinterpret_cast<sockaddr *>(&addr),&len) || listen(sock->fd, SOMAXCONN))
            return false;
        auto key = std::make_unique<Identity>();
        if (!key->load(c.identity) || !hexString(key->fingerprint(),64))
            return false;
        c.port = ntohs(addr.sin_port);
        identity = std::move(key);
        listener = std::move(sock);
        return true;
    }
    void stop() {
        listener.reset();
        for (auto &job : jobs) {
            job->peer.cancel();
            if (job->ready.exchange(false))
                job->answer.set_value({Status::Unavailable});
        }
        jobs.clear();
        identity.reset();
    }
    template<class Handler> void poll(Handler handle) {
        if (!listener)
            return;
        std::erase_if(jobs,[&](auto &j) {
            if (j->thread.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
                return true;
            bool expired = now() > j->started + 11000;
            if (expired)
                j->peer.cancel();
            if (j->ready.exchange(false))
                j->answer.set_value(expired ? Reply{Status::Unavailable} : handle(j->request));
            return false;
        });
        // Bound concurrent TLS handshakes. Other clients wait in the OS backlog.
        while (jobs.size() < 12) {
#ifdef _WIN32
            auto fd = accept(listener->fd,nullptr,nullptr);
#else
            auto fd = accept4(listener->fd,nullptr,nullptr,SOCK_CLOEXEC);
#endif
            if (fd == invalidSocket)
                break;
            auto job = std::make_unique<Job>(fd);
            if (!job->peer.prepare() || !job->peer.blocking(true))
                continue;
            try {
                job->thread = std::async(std::launch::async, [p = job.get(), key = identity.get()] {
                    p->serve(*key);
                });
                jobs.push_back(std::move(job));
            } catch (const std::system_error &) { break; }
        }
    }
};
} // namespace sharing
