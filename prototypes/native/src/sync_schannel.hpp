#pragma once
#ifndef SECURITY_WIN32
#define SECURITY_WIN32
#endif
#ifndef SCHANNEL_USE_BLACKLISTS
#define SCHANNEL_USE_BLACKLISTS
#endif
#include <winternl.h>
#include <security.h>
#include <schannel.h>
#include <ncrypt.h>
#pragma comment(lib, "secur32.lib")
#pragma comment(lib, "ncrypt.lib")
#pragma comment(lib, "crypt32.lib")

namespace sharing {
inline wstring leafHash(PCCERT_CONTEXT certificate) {
    uint8_t hash[32];
    DWORD size = sizeof(hash);
    if (!certificate || !CryptHashCertificate2(BCRYPT_SHA256_ALGORITHM, 0, nullptr,
            certificate->pbCertEncoded, certificate->cbCertEncoded, hash, &size) || size != sizeof(hash))
        return {};
    constexpr wchar_t digits[] = L"0123456789abcdef";
    wstring value;
    for (auto b : hash) {
        value += digits[b >> 4];
        value += digits[b & 15];
    }
    return value;
}

struct Credentials {
    CredHandle handle;
    Credentials() { SecInvalidateHandle(&handle); }
    Credentials(const Credentials &) = delete;
    Credentials &operator=(const Credentials &) = delete;
    ~Credentials() { release(); }
    void release() {
        if (SecIsValidHandle(&handle)) {
            FreeCredentialsHandle(&handle);
            SecInvalidateHandle(&handle);
        }
    }
    bool open(PCCERT_CONTEXT cert) {
        TLS_PARAMETERS tls{};
        tls.grbitDisabledProtocols = SP_PROT_PCT1 | SP_PROT_SSL2 | SP_PROT_SSL3 | SP_PROT_TLS1_0 | SP_PROT_TLS1_1;
        SCH_CREDENTIALS cfg{};
        cfg.dwVersion = SCH_CREDENTIALS_VERSION;
        cfg.cTlsParameters = 1;
        cfg.pTlsParameters = &tls;
        cfg.dwFlags = SCH_CRED_DISABLE_RECONNECTS | SCH_USE_STRONG_CRYPTO;
        if (cert) {
            cfg.cCreds = 1;
            cfg.paCred = &cert;
        } else
            cfg.dwFlags |= SCH_CRED_MANUAL_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS;
        auto role = cert ? SECPKG_CRED_INBOUND : SECPKG_CRED_OUTBOUND;
        return AcquireCredentialsHandleW(nullptr, const_cast<LPWSTR>(UNISP_NAME_W), role, nullptr, &cfg, nullptr,
                                         nullptr, &handle, nullptr) == SEC_E_OK;
    }
};

// Server identity belongs to the encrypted COSMOS profile. No certificate is
// installed in the OS trust store. The client pins the exact leaf before use.
struct Identity {
    PCCERT_CONTEXT certificate = nullptr;
    NCRYPT_PROV_HANDLE provider = 0;
    NCRYPT_KEY_HANDLE key = 0;
    bool persisted = false;
    Credentials credentials;
    Identity() = default;
    Identity(const Identity &) = delete;
    Identity &operator=(const Identity &) = delete;
    ~Identity() {
        credentials.release();
        if (certificate)
            CertFreeCertificateContext(certificate);
        if (key && (!persisted || NCryptDeleteKey(key, NCRYPT_SILENT_FLAG)))
            NCryptFreeObject(key);
        if (provider)
            NCryptFreeObject(provider);
    }
    wstring fingerprint() const { return leafHash(certificate); }
    bool load(vector<uint8_t> &saved) {
        if (provider || saved.size() > 32768 || NCryptOpenStorageProvider(&provider, MS_KEY_STORAGE_PROVIDER, 0))
            return false;
        if (saved.empty()) {
            DWORD policy = NCRYPT_ALLOW_EXPORT_FLAG | NCRYPT_ALLOW_PLAINTEXT_EXPORT_FLAG, bits = 2048;
            if (NCryptCreatePersistedKey(provider, &key, NCRYPT_RSA_ALGORITHM, nullptr, 0, 0) ||
                NCryptSetProperty(key, NCRYPT_LENGTH_PROPERTY, (PBYTE)&bits, sizeof(bits), 0) ||
                NCryptSetProperty(key, NCRYPT_EXPORT_POLICY_PROPERTY, (PBYTE)&policy, sizeof(policy), 0) ||
                NCryptFinalizeKey(key, 0))
                return false;
            BYTE encoded[128];
            CERT_NAME_BLOB name{sizeof(encoded), encoded};
            if (!CertStrToNameW(X509_ASN_ENCODING, L"CN=COSMOS", CERT_X500_NAME_STR, nullptr,
                                encoded, &name.cbData, nullptr))
                return false;
            CRYPT_ALGORITHM_IDENTIFIER signature{const_cast<LPSTR>(szOID_RSA_SHA256RSA), {}};
            SYSTEMTIME until{};
            GetSystemTime(&until);
            until.wYear += 10;
            if (until.wMonth == 2 && until.wDay == 29)
                until.wDay = 28;
            certificate = CertCreateSelfSignCertificate(key, &name, CERT_CREATE_SELFSIGN_NO_KEY_INFO,
                                                        nullptr, &signature, nullptr, &until, nullptr);
            DWORD size = 0;
            if (!certificate || NCryptExportKey(key, 0, BCRYPT_RSAFULLPRIVATE_BLOB, nullptr,
                    nullptr, 0, &size, 0) || size + certificate->cbCertEncoded + sizeof(DWORD) > 32768)
                return false;
            size_t offset = sizeof(DWORD) + certificate->cbCertEncoded;
            vector<uint8_t> bytes(offset + size);
            transfer::Wipe wipe{bytes};
            memcpy(bytes.data(), &certificate->cbCertEncoded, sizeof(DWORD));
            memcpy(bytes.data() + sizeof(DWORD), certificate->pbCertEncoded, certificate->cbCertEncoded);
            if (NCryptExportKey(key, 0, BCRYPT_RSAFULLPRIVATE_BLOB, nullptr, bytes.data() + offset, size, &size, 0))
                return false;
            saved.swap(bytes);
            NCryptFreeObject(key);
            key = 0;
        }
        DWORD size = 0;
        if (saved.size() <= sizeof(size))
            return false;
        memcpy(&size, saved.data(), sizeof(size));
        if (!size || size >= saved.size() - sizeof(size))
            return false;
        auto data = saved.data() + sizeof(size);
        if (!certificate)
            certificate = CertCreateCertificateContext(X509_ASN_ENCODING, data, size);
        // SChannel runs in LSASS and cannot use a process-local key handle.
        // Use a fresh current-user container. Never overwrite an existing key.
        uint8_t token[16];
        if (!certificate || BCryptGenRandom(nullptr, token, sizeof(token), BCRYPT_USE_SYSTEM_PREFERRED_RNG))
            return false;
        wstring name = L"COSMOS-";
        for (auto b : token) {
            name += L"0123456789abcdef"[b >> 4];
            name += L"0123456789abcdef"[b & 15];
        }
        NCryptBuffer arg{DWORD((name.size() + 1) * sizeof(wchar_t)), NCRYPTBUFFER_PKCS_KEY_NAME, name.data()};
        NCryptBufferDesc args{NCRYPTBUFFER_VERSION, 1, &arg};
        if (NCryptImportKey(provider, 0, BCRYPT_RSAFULLPRIVATE_BLOB, &args, &key,
                            data + size, DWORD(saved.size() - sizeof(size) - size), NCRYPT_SILENT_FLAG))
            return false;
        persisted = true;
        CRYPT_KEY_PROV_INFO info{};
        info.pwszContainerName = name.data();
        info.pwszProvName = const_cast<LPWSTR>(MS_KEY_STORAGE_PROVIDER);
        // Keep dwKeySpec zero for a CNG provider. SSPI retains its credential
        // after acquisition, so delete the container before accepting clients.
        bool ok = CertSetCertificateContextProperty(certificate, CERT_KEY_PROV_INFO_PROP_ID, 0, &info) &&
                  credentials.open(certificate);
        if (NCryptDeleteKey(key, NCRYPT_SILENT_FLAG))
            return false;
        key = 0;
        return ok;
    }
};

struct SecureStream {
    explicit SecureStream(SOCKET socket) : fd(socket) {
        SecInvalidateHandle(&context);
    }
    SecureStream(const SecureStream &) = delete;
    SecureStream &operator=(const SecureStream &) = delete;
    ~SecureStream() {
        if (SecIsValidHandle(&context))
            DeleteSecurityContext(&context);
        SecureZeroMemory(encrypted.data(), encrypted.size());
        if (!plain.empty())
            SecureZeroMemory(plain.data(), plain.size());
    }
    wstring fingerprint() const { return peer; }

    bool handshake(Identity *server) {
        if (SecIsValidHandle(&context) || SecIsValidHandle(&client.handle) ||
            (!server && !client.open(nullptr)))
            return false;
        auto &credentials = server ? server->credentials.handle : client.handle;
        if (!SecIsValidHandle(&credentials))
            return false;
        constexpr ULONG clientFlags = ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT |
                                      ISC_REQ_CONFIDENTIALITY | ISC_REQ_STREAM | ISC_REQ_MANUAL_CRED_VALIDATION;
        constexpr ULONG serverFlags = ASC_REQ_ALLOCATE_MEMORY | ASC_REQ_SEQUENCE_DETECT | ASC_REQ_REPLAY_DETECT |
                                      ASC_REQ_CONFIDENTIALITY | ASC_REQ_STREAM;
        for (int step = 0; step < 128; ++step) {
            bool first = !SecIsValidHandle(&context);
            if ((server || !first) && !used && !readMore())
                return false;
            SecBuffer input[2]{{used, SECBUFFER_TOKEN, encrypted.data()}, {}};
            SecBufferDesc in{SECBUFFER_VERSION, 2, input};
            SecBuffer output{0, SECBUFFER_TOKEN, nullptr};
            SecBufferDesc out{SECBUFFER_VERSION, 1, &output};
            ULONG attrs = 0;
            auto prior = first ? nullptr : &context;
            auto status = server
                ? AcceptSecurityContext(&credentials, prior, &in, serverFlags, SECURITY_NATIVE_DREP,
                                        &context, &out, &attrs, nullptr)
                : InitializeSecurityContextW(&credentials, prior, nullptr, clientFlags, 0, SECURITY_NATIVE_DREP,
                                             first ? nullptr : &in, 0, &context, &out, &attrs, nullptr);
            bool sent = !output.cbBuffer || writeRecord(output.pvBuffer, output.cbBuffer);
            if (output.pvBuffer)
                FreeContextBuffer(output.pvBuffer);
            if (!sent)
                return false;
            if (status == SEC_E_INCOMPLETE_MESSAGE) {
                if (!readMore())
                    return false;
                continue;
            }
            if (status != SEC_E_OK && status != SEC_I_CONTINUE_NEEDED)
                return false;
            DWORD extra = input[1].BufferType == SECBUFFER_EXTRA ? input[1].cbBuffer : 0;
            if (extra > used)
                return false;
            keep(extra);
            if (status == SEC_E_OK) {
                SecPkgContext_ConnectionInfo info{};
                if (!(attrs & (server ? ASC_RET_CONFIDENTIALITY : ISC_RET_CONFIDENTIALITY)) ||
                    QueryContextAttributesW(&context, SECPKG_ATTR_CONNECTION_INFO, &info) != SEC_E_OK ||
                    !(info.dwProtocol & (SP_PROT_TLS1_2 | SP_PROT_TLS1_3)) ||
                    QueryContextAttributesW(&context, SECPKG_ATTR_STREAM_SIZES, &sizes) != SEC_E_OK ||
                    !sizes.cbMaximumMessage || sizes.cbMaximumMessage > 65536)
                    return false;
                if (!server) {
                    PCCERT_CONTEXT cert = nullptr;
                    if (QueryContextAttributesW(&context, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &cert) != SEC_E_OK || !cert)
                        return false;
                    peer = leafHash(cert);
                    CertFreeCertificateContext(cert);
                    if (peer.empty())
                        return false;
                }
                established = true;
                return true;
            }
        }
        return false;
    }

    bool sendAll(std::span<const uint8_t> bytes) {
        if (!established)
            return false;
        vector<uint8_t> record(sizes.cbHeader + sizes.cbMaximumMessage + sizes.cbTrailer);
        transfer::Wipe wipe{record};
        while (!bytes.empty()) {
            ULONG n = ULONG(min<size_t>(bytes.size(), sizes.cbMaximumMessage));
            auto p = record.data();
            memcpy(p + sizes.cbHeader, bytes.data(), n);
            SecBuffer frames[4]{{sizes.cbHeader, SECBUFFER_STREAM_HEADER, p}, {n, SECBUFFER_DATA, p + sizes.cbHeader},
                                {sizes.cbTrailer, SECBUFFER_STREAM_TRAILER, p + sizes.cbHeader + n}, {}};
            SecBufferDesc msg{SECBUFFER_VERSION, 4, frames};
            if (EncryptMessage(&context, 0, &msg, 0) != SEC_E_OK ||
                !writeRecord(p, frames[0].cbBuffer + frames[1].cbBuffer + frames[2].cbBuffer))
                return false;
            bytes = bytes.subspan(n);
        }
        return true;
    }
    bool receiveAll(std::span<uint8_t> bytes) {
        if (!established)
            return false;
        while (!bytes.empty()) {
            if (offset != plain.size()) {
                size_t n = min(bytes.size(), plain.size() - offset);
                memcpy(bytes.data(), plain.data() + offset, n);
                SecureZeroMemory(plain.data() + offset, n);
                offset += n;
                bytes = bytes.subspan(n);
                continue;
            }
            if (!used && !readMore())
                return false;
            SecBuffer frames[4]{{used, SECBUFFER_DATA, encrypted.data()}, {}, {}, {}};
            SecBufferDesc msg{SECBUFFER_VERSION, 4, frames};
            auto status = DecryptMessage(&context, &msg, 0, nullptr);
            if (status == SEC_E_INCOMPLETE_MESSAGE) {
                if (!readMore())
                    return false;
                continue;
            }
            if (status != SEC_E_OK)
                return false;
            offset = 0;
            plain.clear();
            DWORD extra = 0;
            for (auto &frame : frames) {
                if (frame.BufferType == SECBUFFER_EXTRA)
                    extra = frame.cbBuffer;
                if (frame.BufferType == SECBUFFER_DATA && frame.cbBuffer) {
                    auto p = static_cast<uint8_t *>(frame.pvBuffer);
                    plain.insert(plain.end(), p, p + frame.cbBuffer);
                }
            }
            if (extra >= used)
                return false;
            keep(extra);
        }
        return true;
    }

  private:
    SOCKET fd;
    Credentials client;
    CtxtHandle context;
    bool established = false;
    SecPkgContext_StreamSizes sizes{};
    wstring peer;
    vector<uint8_t> encrypted = vector<uint8_t>(65536), plain;
    DWORD used = 0;
    size_t offset = 0;
    void keep(DWORD extra) {
        if (extra)
            memmove(encrypted.data(), encrypted.data() + used - extra, extra);
        used = extra;
    }
    bool readMore() {
        if (used == encrypted.size())
            return false;
        int n = recv(fd, reinterpret_cast<char *>(encrypted.data() + used), int(encrypted.size() - used), 0);
        if (n <= 0)
            return false;
        used += n;
        return true;
    }
    bool writeRecord(const void *data, DWORD length) {
        auto p = static_cast<const char *>(data);
        while (length) {
            int n = send(fd, p, int(length), 0);
            if (n <= 0)
                return false;
            p += n;
            length -= n;
        }
        return true;
    }
};
} // namespace sharing
