#pragma once
#include <cstdint>
#include <array>

// Compile-time string encryption using XOR cipher with random key
namespace StrCrypt {
    constexpr auto time = __TIME__;
    constexpr auto seed = static_cast<int>(time[7]) + static_cast<int>(time[6]) * 10 + 
                          static_cast<int>(time[4]) * 60 + static_cast<int>(time[3]) * 600 + 
                          static_cast<int>(time[1]) * 3600 + static_cast<int>(time[0]) * 36000;

    template <int N>
    struct RandomGenerator {
    private:
        static constexpr unsigned a = 16807;
        static constexpr unsigned m = 2147483647;
        static constexpr unsigned s = RandomGenerator<N - 1>::value;
        static constexpr unsigned lo = a * (s & 0xFFFF);
        static constexpr unsigned hi = a * (s >> 16);
        static constexpr unsigned lo2 = lo + ((hi & 0x7FFF) << 16);
        static constexpr unsigned hi2 = hi >> 15;
        static constexpr unsigned lo3 = lo2 + hi;
    public:
        static constexpr unsigned max = m;
        static constexpr unsigned value = lo3 > m ? lo3 - m : lo3;
    };

    template <>
    struct RandomGenerator<0> {
        static constexpr unsigned value = seed;
    };

    template <int N, int M>
    struct RandomInt {
        static constexpr auto value = RandomGenerator<N + 1>::value % M;
    };

    template <size_t N>
    class CryptStr {
    private:
        const char key_;
        std::array<char, N + 1> encrypted_;

    public:
        template <size_t... Is>
        constexpr __forceinline CryptStr(const char* str, std::index_sequence<Is...>) : 
            key_(static_cast<char>(RandomGenerator<10>::value % 0xFF)),
            encrypted_{ {(str[Is] ^ key_)...} } {}

        __forceinline decltype(auto) decrypt() const {
            for (size_t i = 0; i < N; ++i) {
                encrypted_[i] ^= key_;
            }
            encrypted_[N] = '\0';
            return encrypted_.data();
        }
    };
}

#define OBFSTR(str) (StrCrypt::CryptStr<sizeof(str) - 1>(str, std::make_index_sequence<sizeof(str) - 1>()).decrypt())
