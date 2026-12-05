#pragma once
#include <string>
#include <array>

// Compile-time XOR string encryption
namespace EncryptedStrings {
    
    // Ключ шифрования (случайный для каждой компиляции)
    constexpr char XOR_KEY = __TIME__[7] ^ __TIME__[6] ^ __TIME__[4] ^ __TIME__[3] ^ __TIME__[1] ^ __TIME__[0];
    
    // Шифрование одного символа
    constexpr char EncryptChar(char c, size_t index) {
        return c ^ (XOR_KEY + index);
    }
    
    // Дешифрование одного символа
    constexpr char DecryptChar(char c, size_t index) {
        return c ^ (XOR_KEY + index);
    }
    
    // Шифрованная строка (compile-time)
    template<size_t N>
    class EncryptedString {
    public:
        constexpr EncryptedString(const char(&str)[N]) {
            for (size_t i = 0; i < N; i++) {
                encrypted[i] = EncryptChar(str[i], i);
            }
        }
        
        // Дешифровать строку (runtime)
        std::string decrypt() const {
            std::string result;
            result.reserve(N - 1);
            
            for (size_t i = 0; i < N - 1; i++) {
                result += DecryptChar(encrypted[i], i);
            }
            
            return result;
        }
        
        // Дешифровать в статический буфер (без аллокации памяти)
        const char* decrypt_static() const {
            static char buffer[N];
            
            for (size_t i = 0; i < N - 1; i++) {
                buffer[i] = DecryptChar(encrypted[i], i);
            }
            buffer[N - 1] = '\0';
            
            return buffer;
        }
        
    private:
        char encrypted[N];
    };
}

// Макросы для удобного использования
#define ENCRYPT_STRING(str) EncryptedStrings::EncryptedString(str)
#define DECRYPT_STRING(encrypted) (encrypted).decrypt()
#define DECRYPT_STATIC(encrypted) (encrypted).decrypt_static()

// Однострочный макрос для inline использования
#define XORSTR(str) DECRYPT_STRING(ENCRYPT_STRING(str))
#define XORSTR_STATIC(str) DECRYPT_STATIC(ENCRYPT_STRING(str))

// Примеры использования:
// std::string myString = XORSTR("sv_cheats");
// const char* myStaticStr = XORSTR_STATIC("engine.dll");
