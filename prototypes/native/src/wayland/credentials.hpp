#pragma once
// Included inside profile. The system service holds the host key. Its user
// scope binds each credential to the caller on this installation.
namespace credentials {
constexpr char header[] = "COSMOS-PROFILE/2\n";
constexpr size_t prefix = sizeof(header) - 1;
// systemd limits each plaintext credential to 1 MiB. Keep room for Varlink
// framing and support the full 16 MiB COSMOS profile, including large fleets.
constexpr size_t block = 512 * 1024, overhead = 4096;
constexpr size_t maxBlocks = (maxBytes + block - 1) / block;
constexpr size_t maxFile = prefix + sizeof(sd_id128_t) + 4 + maxBytes + maxBlocks * (4 + overhead);

struct Wipe {
    vector<uint8_t> &bytes;
    ~Wipe() {
        if (!bytes.empty())
            explicit_bzero(bytes.data(), bytes.size());
    }
};

inline constexpr char endpoint[] = "/run/systemd/io.systemd.Credentials";
#ifdef COSMOS_TEST
inline const char *socketPath = endpoint;
#else
inline constexpr const char *socketPath = endpoint;
#endif

struct Service {
    sd_varlink *link = nullptr;
    ~Service() { sd_varlink_close_unref(link); }
    bool connect() {
        uid_t peer;
        return sd_varlink_connect_address(&link, socketPath) >= 0 &&
               sd_varlink_get_peer_uid(link, &peer) >= 0 && peer == 0 &&
               sd_varlink_set_relative_timeout(link, 3000000) >= 0 &&
               sd_varlink_set_input_sensitive(link) >= 0;
    }
    bool transform(bool encrypt, const std::string &name, std::span<const uint8_t> input,
                   vector<uint8_t> &output) {
        sd_json_variant *args = nullptr, *data = nullptr, *reply = nullptr;
        if (sd_json_variant_new_base64(&data, input.data(), input.size()) < 0)
            return false;
        sd_json_variant_sensitive(data);
        // Let systemd select its user-scoped key. Explicit host-only mode can
        // yield a system-scoped credential that the user cannot reopen.
        bool ok = sd_json_variant_set_field_string(&args, "scope", "user") >= 0 &&
                  sd_json_variant_set_field_unsigned(&args, "uid", geteuid()) >= 0 &&
                  sd_json_variant_set_field_string(&args, "name", name.c_str()) >= 0 &&
                  sd_json_variant_set_field(&args, encrypt ? "data" : "blob", data) >= 0 &&
                  (encrypt || sd_json_variant_set_field_boolean(&args, "allowNull", 0) >= 0);
        sd_json_variant_unref(data);
        const char *method = encrypt ? "io.systemd.Credentials.Encrypt" : "io.systemd.Credentials.Decrypt";
        if (ok)
            ok = sd_varlink_call(link, method, args, &reply, nullptr) >= 0;
        sd_json_variant_unref(args);
        if (!ok || !reply)
            return false;
        auto field = sd_json_variant_by_key(reply, encrypt ? "blob" : "data");
        void *decoded = nullptr;
        size_t size = 0;
        if (!field || sd_json_variant_unbase64(field, &decoded, &size) < 0)
            return false;
        ok = size && size <= (encrypt ? block + overhead : block);
        if (ok) {
            auto first = static_cast<uint8_t *>(decoded);
            output.assign(first, first + size);
        }
        explicit_bzero(decoded, size);
        free(decoded);
        return ok;
    }
};

// systemd authenticates the name as well as the payload. A fresh identifier,
// block count and position prevent substitution across writes and reordering.
inline std::string name(sd_id128_t id, int count, int index) {
    char text[SD_ID128_STRING_MAX];
    return std::string("cosmos-profile-v2-") + sd_id128_to_string(id, text) + "-" +
           std::to_string(count) + "-" + std::to_string(index);
}

inline bool seal(std::span<const uint8_t> plain, vector<uint8_t> &file) {
    Service service;
    sd_id128_t id;
    if (plain.empty() || plain.size() > maxBytes || sd_id128_randomize(&id) < 0 || !service.connect())
        return false;
    Writer out;
    int count = int((plain.size() + block - 1) / block);
    out.bytes.assign(header, header + prefix);
    out.number(count);
    out.bytes.insert(out.bytes.end(), id.bytes, id.bytes + sizeof(id.bytes));
    for (int i = 0; i < count; ++i) {
        auto chunk = plain.first(min(block, plain.size()));
        vector<uint8_t> blob;
        if (!service.transform(true, name(id, count, i), chunk, blob))
            return false;
        out.number(uint32_t(blob.size()));
        out.bytes.insert(out.bytes.end(), blob.begin(), blob.end());
        plain = plain.subspan(chunk.size());
    }
    file = std::move(out.bytes);
    return true;
}

inline bool unseal(std::span<const uint8_t> file, vector<uint8_t> &plain) {
    if (file.size() > maxFile || file.size() < prefix || memcmp(file.data(), header, prefix))
        return false;
    Reader in{file.subspan(prefix)};
    try {
        int count = in.number(maxBlocks, 1);
        sd_id128_t id;
        if (in.bytes.size() < sizeof(id.bytes))
            return false;
        memcpy(id.bytes, in.bytes.data(), sizeof(id.bytes));
        in.bytes = in.bytes.subspan(sizeof(id.bytes));
        Service service;
        if (!service.connect())
            return false;
        plain.reserve(min(file.size(), maxBytes));
        for (int i = 0; i < count; ++i) {
            size_t n = in.number(block + overhead, 1);
            vector<uint8_t> chunk;
            Wipe wipe{chunk};
            if (in.bytes.size() < n ||
                !service.transform(false, name(id, count, i), in.bytes.first(n), chunk) ||
                (i + 1 < count && chunk.size() != block) || plain.size() + chunk.size() > maxBytes)
                return false;
            plain.insert(plain.end(), chunk.begin(), chunk.end());
            in.bytes = in.bytes.subspan(n);
        }
        return in.bytes.empty();
    } catch (Invalid) {
        return false;
    }
}
} // namespace credentials
