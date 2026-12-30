#pragma once
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <openssl/rsa.h>
#include <signal.h>
namespace sharing {
inline wstring leafPin(X509 *cert) {
    uint8_t hash[32];
    unsigned int n = 0;
    return cert && X509_digest(cert, EVP_sha256(), hash, &n) && n == 32 ? hexText(hash) : L"";
}
using Context = std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)>;
inline Context tlsContext(bool server) {
    Context ctx(SSL_CTX_new(server ? TLS_server_method() : TLS_client_method()), SSL_CTX_free);
    if (!ctx || !SSL_CTX_set_min_proto_version(ctx.get(), TLS1_2_VERSION))
        return {nullptr, SSL_CTX_free};
    SSL_CTX_set_options(ctx.get(), SSL_OP_NO_TICKET | SSL_OP_NO_RENEGOTIATION | SSL_OP_NO_COMPRESSION);
    SSL_CTX_set_session_cache_mode(ctx.get(), SSL_SESS_CACHE_OFF);
    if (server)
        SSL_CTX_set_num_tickets(ctx.get(), 0);
    return ctx;
}
struct Identity {
    Context context = tlsContext(true);
    wstring fingerprint() const {
        return context ? leafPin(SSL_CTX_get0_certificate(context.get())) : L"";
    }
    bool load(vector<uint8_t> &saved) {
        if (!context)
            return false;
        std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(nullptr, EVP_PKEY_free);
        std::unique_ptr<X509, decltype(&X509_free)> cert(nullptr, X509_free);
        if (saved.empty()) {
            key.reset(EVP_RSA_gen(2048));
            cert.reset(X509_new());
            auto *x = cert.get();
            std::unique_ptr<X509_NAME, decltype(&X509_NAME_free)> subject(X509_NAME_new(), X509_NAME_free);
            if (!key || !x || !subject || !X509_set_version(x, 2) ||
                !ASN1_INTEGER_set(X509_get_serialNumber(x), 1) ||
                !X509_gmtime_adj(X509_getm_notBefore(x), -300) ||
                !X509_gmtime_adj(X509_getm_notAfter(x), 10L*365*86400) ||
                !X509_set_pubkey(x, key.get()) ||
                !X509_NAME_add_entry_by_txt(subject.get(), "CN", MBSTRING_ASC,
                    reinterpret_cast<const unsigned char *>("COSMOS"), -1, -1, 0) ||
                !X509_set_subject_name(x, subject.get()) || !X509_set_issuer_name(x, subject.get()) ||
                !X509_sign(x, key.get(), EVP_sha256()))
                return false;
            int a = i2d_X509(x, nullptr), b = i2d_PrivateKey(key.get(), nullptr);
            if (a <= 0 || b <= 0 || a + b > 32768)
                return false;
            saved.resize(a+b);
            auto *p = saved.data();
            if (i2d_X509(x, &p) != a || i2d_PrivateKey(key.get(), &p) != b)
                return false;
        } else {
            const uint8_t *p = saved.data(), *end = p + saved.size();
            cert.reset(d2i_X509(nullptr, &p, end-p));
            key.reset(d2i_AutoPrivateKey(nullptr, &p, end-p));
            if (!key || !cert || p != end)
                return false;
        }
        return SSL_CTX_use_certificate(context.get(), cert.get()) == 1 &&
               SSL_CTX_use_PrivateKey(context.get(), key.get()) == 1 &&
               SSL_CTX_check_private_key(context.get()) == 1 && !fingerprint().empty();
    }
};
struct SecureStream {
    int fd;
    Context local{nullptr, SSL_CTX_free};
    std::unique_ptr<SSL, decltype(&SSL_free)> stream{nullptr, SSL_free};
    explicit SecureStream(int socket) : fd(socket) {
        // Only the dedicated TLS worker may receive SIGPIPE from OpenSSL.
        sigset_t set;
        sigemptyset(&set);
        sigaddset(&set, SIGPIPE);
        pthread_sigmask(SIG_BLOCK, &set, nullptr);
    }
    bool handshake(Identity *server) {
        if (!server)
            local = tlsContext(false);
        SSL_CTX *ctx = server ? server->context.get() : local.get();
        if (!ctx)
            return false;
        stream.reset(SSL_new(ctx));
        if (!stream || !SSL_set_fd(stream.get(), fd))
            return false;
        // The client pins this self-signed leaf before sending the first application byte.
        return (server ? SSL_accept(stream.get()) : SSL_connect(stream.get())) == 1;
    }
    wstring fingerprint() const { return leafPin(SSL_get0_peer_certificate(stream.get())); }
    bool sendAll(std::span<const uint8_t> bytes) {
        while (!bytes.empty()) {
            size_t n = 0;
            if (!SSL_write_ex(stream.get(), bytes.data(), bytes.size(), &n) || !n)
                return false;
            bytes = bytes.subspan(n);
        }
        return true;
    }
    bool receiveAll(std::span<uint8_t> bytes) {
        while (!bytes.empty()) {
            size_t n = 0;
            if (!SSL_read_ex(stream.get(), bytes.data(), bytes.size(), &n) || !n)
                return false;
            bytes = bytes.subspan(n);
        }
        return true;
    }
};
} // namespace sharing
