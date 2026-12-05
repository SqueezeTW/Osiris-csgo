#pragma once
#include <Windows.h>
#include <unordered_map>
#include <string>

// Cvar Spoofer - возвращает "чистые" значения при запросе сервером
class CvarSpoof {
public:
    static void Initialize();
    static void Shutdown();
    
    // Добавить переменную для спуфинга
    static void AddSpoofedCvar(const char* name, float cleanValue);
    static void AddSpoofedCvar(const char* name, int cleanValue);
    static void AddSpoofedCvar(const char* name, const char* cleanValue);
    
    // Удалить переменную
    static void RemoveSpoofedCvar(const char* name);
    
    // Получить "чистое" значение для сервера
    static bool GetSpoofedFloat(const char* name, float& outValue);
    static bool GetSpoofedInt(const char* name, int& outValue);
    static bool GetSpoofedString(const char* name, std::string& outValue);
    
private:
    struct SpoofedValue {
        enum Type { FLOAT, INT, STRING } type;
        
        union {
            float floatValue;
            int intValue;
        };
        std::string stringValue;
        
        SpoofedValue(float v) : type(FLOAT), floatValue(v) {}
        SpoofedValue(int v) : type(INT), intValue(v) {}
        SpoofedValue(const char* v) : type(STRING), stringValue(v) {}
    };
    
    static std::unordered_map<std::string, SpoofedValue> g_spoofedCvars;
    static bool g_initialized;
};
