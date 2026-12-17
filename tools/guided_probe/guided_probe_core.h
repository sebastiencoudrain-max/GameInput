// Portable core of the guided GameInput probe: JSONL writer, SHA-256, result
// accounting. No Windows or GameInput dependency, so it is unit-tested on Linux
// (tools/tests/guided_probe_core_tests.cpp). Same file is used by the Windows exe.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace guided
{
    // ---- SHA-256 (FIPS 180-4) -------------------------------------------
    class Sha256
    {
    public:
        Sha256() { reset(); }
        void reset()
        {
            static const uint32_t init[8] = {0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,
                                             0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u};
            std::memcpy(h_, init, sizeof(h_));
            len_ = 0; fill_ = 0;
        }
        void update(const void* data, size_t n)
        {
            const uint8_t* p = static_cast<const uint8_t*>(data);
            len_ += n;
            while (n)
            {
                const size_t take = (64 - fill_ < n) ? 64 - fill_ : n;
                std::memcpy(buf_ + fill_, p, take);
                fill_ += take; p += take; n -= take;
                if (fill_ == 64) { block(buf_); fill_ = 0; }
            }
        }
        std::string hex()
        {
            const uint64_t bits = static_cast<uint64_t>(len_) * 8u;
            const uint8_t one = 0x80, zero = 0;
            update(&one, 1);
            while (fill_ != 56) update(&zero, 1);
            uint8_t lenbe[8];
            for (int i = 0; i < 8; ++i) lenbe[i] = static_cast<uint8_t>(bits >> (56 - 8 * i));
            update(lenbe, 8);
            static const char* d = "0123456789abcdef";
            std::string out;
            for (int i = 0; i < 8; ++i)
                for (int s = 28; s >= 0; s -= 4) out.push_back(d[(h_[i] >> s) & 0xF]);
            reset();
            return out;
        }
    private:
        static uint32_t rotr(uint32_t x, unsigned n) { return (x >> n) | (x << (32 - n)); }
        void block(const uint8_t* b)
        {
            static const uint32_t k[64] = {
                0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
                0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
                0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
                0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
                0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
                0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
                0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
                0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
            uint32_t w[64];
            for (int i = 0; i < 16; ++i)
                w[i] = (uint32_t(b[4*i]) << 24) | (uint32_t(b[4*i+1]) << 16) | (uint32_t(b[4*i+2]) << 8) | b[4*i+3];
            for (int i = 16; i < 64; ++i)
            {
                const uint32_t s0 = rotr(w[i-15],7) ^ rotr(w[i-15],18) ^ (w[i-15] >> 3);
                const uint32_t s1 = rotr(w[i-2],17) ^ rotr(w[i-2],19) ^ (w[i-2] >> 10);
                w[i] = w[i-16] + s0 + w[i-7] + s1;
            }
            uint32_t a=h_[0],bb=h_[1],c=h_[2],d=h_[3],e=h_[4],f=h_[5],g=h_[6],h=h_[7];
            for (int i = 0; i < 64; ++i)
            {
                const uint32_t S1 = rotr(e,6) ^ rotr(e,11) ^ rotr(e,25);
                const uint32_t ch = (e & f) ^ (~e & g);
                const uint32_t t1 = h + S1 + ch + k[i] + w[i];
                const uint32_t S0 = rotr(a,2) ^ rotr(a,13) ^ rotr(a,22);
                const uint32_t mj = (a & bb) ^ (a & c) ^ (bb & c);
                const uint32_t t2 = S0 + mj;
                h=g; g=f; f=e; e=d+t1; d=c; c=bb; bb=a; a=t1+t2;
            }
            h_[0]+=a; h_[1]+=bb; h_[2]+=c; h_[3]+=d; h_[4]+=e; h_[5]+=f; h_[6]+=g; h_[7]+=h;
        }
        uint32_t h_[8];
        uint8_t buf_[64];
        size_t fill_ = 0;
        uint64_t len_ = 0;
    };

    inline std::string sha256Hex(const void* data, size_t n)
    {
        Sha256 s; s.update(data, n); return s.hex();
    }

    // ---- JSON line builder ------------------------------------------------
    // One flat object per line (JSONL). Keys must be plain identifiers.
    class JsonLine
    {
    public:
        JsonLine& str(const char* key, const std::string& value)
        {
            key_(key); out_ += '"'; escape_(value); out_ += '"'; return *this;
        }
        JsonLine& num(const char* key, long long value)
        {
            key_(key); out_ += std::to_string(value); return *this;
        }
        JsonLine& unum(const char* key, unsigned long long value)
        {
            key_(key); out_ += std::to_string(value); return *this;
        }
        JsonLine& hex(const char* key, unsigned long long value)
        {
            char b[24]; std::snprintf(b, sizeof(b), "0x%llX", value);
            return str(key, b);
        }
        JsonLine& flag(const char* key, bool value)
        {
            key_(key); out_ += value ? "true" : "false"; return *this;
        }
        JsonLine& real(const char* key, double value)
        {
            char b[40]; std::snprintf(b, sizeof(b), "%.3f", value);
            key_(key); out_ += b; return *this;
        }
        // Append the fields of another line (flat objects only).
        JsonLine& merge(const JsonLine& other)
        {
            if (other.out_.empty()) return *this;
            if (out_.empty()) out_ = other.out_;
            else { out_ += ','; out_.append(other.out_, 1, std::string::npos); }
            return *this;
        }
        std::string finish() const { return (out_.empty() ? std::string("{") : out_) + "}"; }
    private:
        void key_(const char* key)
        {
            out_ += out_.empty() ? "{" : ",";
            out_ += '"'; out_ += key; out_ += "\":";
        }
        void escape_(const std::string& s)
        {
            for (unsigned char c : s)
            {
                switch (c)
                {
                case '"': out_ += "\\\""; break;
                case '\\': out_ += "\\\\"; break;
                case '\n': out_ += "\\n"; break;
                case '\r': out_ += "\\r"; break;
                case '\t': out_ += "\\t"; break;
                default:
                    if (c < 0x20) { char b[8]; std::snprintf(b, sizeof(b), "\\u%04x", c); out_ += b; }
                    else out_ += static_cast<char>(c);
                }
            }
        }
        std::string out_;
    };

    // ---- Result accounting --------------------------------------------------
    enum class Verdict { Pass, Fail, Skip, Info };

    inline const char* verdictName(Verdict v)
    {
        switch (v)
        {
        case Verdict::Pass: return "pass";
        case Verdict::Fail: return "fail";
        case Verdict::Skip: return "skip";
        default: return "info";
        }
    }

    struct Tally
    {
        unsigned pass = 0, fail = 0, skip = 0, info = 0;
        void add(Verdict v)
        {
            switch (v)
            {
            case Verdict::Pass: ++pass; break;
            case Verdict::Fail: ++fail; break;
            case Verdict::Skip: ++skip; break;
            default: ++info; break;
            }
        }
    };

    // Parse an answer typed by the person. Accepts French/English y/n/s.
    // Returns Pass for yes, Fail for no, Skip for skip, Info if unrecognised.
    inline Verdict parseAnswer(const std::string& s)
    {
        std::string t;
        for (char c : s) if (c != ' ' && c != '\t' && c != '\r' && c != '\n') t.push_back(static_cast<char>(c | 0x20));
        if (t == "o" || t == "oui" || t == "y" || t == "yes") return Verdict::Pass;
        if (t == "n" || t == "non" || t == "no") return Verdict::Fail;
        if (t == "s" || t == "skip" || t == "passer") return Verdict::Skip;
        return Verdict::Info;
    }

    // Fixed button table shared by the probe and its tests (project ABI values).
    struct ButtonName { uint32_t mask; const char* name; };
    inline const std::vector<ButtonName>& buttonNames()
    {
        static const std::vector<ButtonName> v = {
            {0x0004,"A"},{0x0008,"B"},{0x0010,"X"},{0x0020,"Y"},
            {0x0001,"Menu"},{0x0002,"View"},
            {0x0400,"LeftShoulder"},{0x0800,"RightShoulder"},
            {0x1000,"LeftThumbstick"},{0x2000,"RightThumbstick"},
            {0x0040,"DPadUp"},{0x0080,"DPadDown"},{0x0100,"DPadLeft"},{0x0200,"DPadRight"}};
        return v;
    }
    inline std::string buttonList(uint32_t mask)
    {
        std::string out;
        for (const auto& b : buttonNames())
            if (mask & b.mask) { if (!out.empty()) out += '+'; out += b.name; }
        return out.empty() ? "none" : out;
    }
}
