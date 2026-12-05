#include "CvarSpoof.h"

std::unordered_map<std::string, CvarSpoof::SpoofedValue> CvarSpoof::g_spoofedCvars;
bool CvarSpoof::g_initialized = false;

void CvarSpoof::Initialize() {
    if (g_initialized)
        return;
    
    // Добавляем стандартные подозрительные cvars с "чистыми" значениями
    
    // FOV (по умолчанию 90, но многие читы ставят 130+)
    AddSpoofedCvar("fov_cs_debug", 0.0f);
    
    // Developer режим
    AddSpoofedCvar("developer", 0);
    
    // Отладочные команды
    AddSpoofedCvar("sv_cheats", 0);
    AddSpoofedCvar("mat_wireframe", 0);
    AddSpoofedCvar("r_drawothermodels", 1); // 1 = normal, 2 = wireframe (wallhack)
    
    // Графические настройки, которые могут выдать чит
    AddSpoofedCvar("mat_postprocess_enable", 1);
    AddSpoofedCvar("mat_hdr_level", 2);
    
    // Network debugging
    AddSpoofedCvar("net_showfragments", 0);
    AddSpoofedCvar("net_graph", 0);
    
    // Viewmodel FOV (часто увеличивают в читах)
    AddSpoofedCvar("viewmodel_fov", 60.0f);
    
    g_initialized = true;
}

void CvarSpoof::Shutdown() {
    if (!g_initialized)
        return;
    
    g_spoofedCvars.clear();
    g_initialized = false;
}

void CvarSpoof::AddSpoofedCvar(const char* name, float cleanValue) {
    if (!name)
        return;
    
    g_spoofedCvars.emplace(name, SpoofedValue(cleanValue));
}

void CvarSpoof::AddSpoofedCvar(const char* name, int cleanValue) {
    if (!name)
        return;
    
    g_spoofedCvars.emplace(name, SpoofedValue(cleanValue));
}

void CvarSpoof::AddSpoofedCvar(const char* name, const char* cleanValue) {
    if (!name || !cleanValue)
        return;
    
    g_spoofedCvars.emplace(name, SpoofedValue(cleanValue));
}

void CvarSpoof::RemoveSpoofedCvar(const char* name) {
    if (!name)
        return;
    
    auto it = g_spoofedCvars.find(name);
    if (it != g_spoofedCvars.end()) {
        g_spoofedCvars.erase(it);
    }
}

bool CvarSpoof::GetSpoofedFloat(const char* name, float& outValue) {
    if (!name)
        return false;
    
    auto it = g_spoofedCvars.find(name);
    if (it != g_spoofedCvars.end() && it->second.type == SpoofedValue::FLOAT) {
        outValue = it->second.floatValue;
        return true;
    }
    
    return false;
}

bool CvarSpoof::GetSpoofedInt(const char* name, int& outValue) {
    if (!name)
        return false;
    
    auto it = g_spoofedCvars.find(name);
    if (it != g_spoofedCvars.end() && it->second.type == SpoofedValue::INT) {
        outValue = it->second.intValue;
        return true;
    }
    
    return false;
}

bool CvarSpoof::GetSpoofedString(const char* name, std::string& outValue) {
    if (!name)
        return false;
    
    auto it = g_spoofedCvars.find(name);
    if (it != g_spoofedCvars.end() && it->second.type == SpoofedValue::STRING) {
        outValue = it->second.stringValue;
        return true;
    }
    
    return false;
}
