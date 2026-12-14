#pragma once
#include <windows.h>
#include <cstddef>
#include <cstdint>

// Compile-time string obfuscation. Per-length XOR key, so no literal from a
// plaintext scan of .rdata. OBFSW additionally produces a wide string for the
// Win32 name APIs (mutex, event, window class).
namespace obf {
    constexpr std::uint8_t kSalt = 0xB7u;

    template <std::size_t N>
    constexpr std::uint8_t key() {
        std::uint8_t k = static_cast<std::uint8_t>((N * 0xC3u) ^ kSalt ^ (N >> 3));
        return k ? k : static_cast<std::uint8_t>(0x5Au);
    }

    template <std::size_t N, std::uint8_t K>
    struct enc {
        char data[N];
        constexpr enc(const char (&s)[N]) : data{} {
            for (std::size_t i = 0; i < N; ++i)
                data[i] = static_cast<char>(s[i] ^ K);
        }
        const char* dec(char (&out)[N]) const {
            for (std::size_t i = 0; i < N; ++i)
                out[i] = static_cast<char>(data[i] ^ K);
            return out;
        }
    };

    template <std::size_t N>
    constexpr auto make(const char (&s)[N]) { return enc<N, key<N>()>(s); }
}

#define OBFS(str) ([]() -> const char* { \
    constexpr auto e = ::obf::make(str); \
    static char b[sizeof(str)]; \
    return e.dec(b); \
}())

#define OBFSW(str) ([]() -> const wchar_t* { \
    constexpr auto e = ::obf::make(str); \
    static char n[sizeof(str)]; \
    static wchar_t b[sizeof(str)]; \
    e.dec(n); \
    MultiByteToWideChar(CP_UTF8, 0, n, -1, b, sizeof(str)); \
    return b; \
}())
