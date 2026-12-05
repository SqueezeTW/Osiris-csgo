#include "ManualMap.h"
#include <iostream>
#include <filesystem>

int main(int argc, char* argv[]) {
    std::cout << "Network Helper Loader" << std::endl;
    std::cout << "===========================\n" << std::endl;
    
    // Определяем путь к DLL
    std::string dllPath;
    if (argc > 1) {
        dllPath = argv[1];
    } else {
        std::filesystem::path exePath = std::filesystem::current_path();
        dllPath = (exePath / "NetworkHelper.dll").string();
    }
    
    std::cout << "DLL Path: " << dllPath << "\n" << std::endl;
    
    // Проверяем существование DLL
    if (!std::filesystem::exists(dllPath)) {
        std::cout << "[-] DLL not found!" << std::endl;
        std::cout << "\nPress any key to exit..." << std::endl;
        std::cin.get();
        return 1;
    }
    
    // Ищем процесс CS:GO
    std::cout << "Searching for csgo.exe..." << std::endl;
    DWORD processId = ManualMap::GetProcessIdByName("csgo.exe");
    
    if (processId == 0) {
        std::cout << "[-] CS:GO not found!" << std::endl;
        std::cout << "[-] Please start CS:GO first." << std::endl;
        std::cout << "\nPress any key to exit..." << std::endl;
        std::cin.get();
        return 1;
    }
    
    std::cout << "[+] Found CS:GO (PID: " << processId << ")\n" << std::endl;
    
    // Инжектируем через Manual Mapping
    std::cout << "Injecting...\n" << std::endl;
    
    if (ManualMap::Inject(processId, dllPath)) {
        std::cout << "\n[+] Successfully injected!" << std::endl;
        std::cout << "[*] Wait 3-5 seconds, then press INSERT in game to open menu" << std::endl;
    } else {
        std::cout << "\n[-] Injection failed!" << std::endl;
    }
    
    std::cout << "\nPress any key to exit..." << std::endl;
    std::cin.get();
    
    return 0;
}
