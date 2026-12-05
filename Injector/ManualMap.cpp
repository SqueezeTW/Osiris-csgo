#include "ManualMap.h"
#include <iostream>
#include <fstream>
#include <vector>

bool ManualMap::Inject(DWORD processId, const std::string& dllPath) {
    std::cout << "[*] Starting injection..." << std::endl;
    
    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, processId);
    if (!hProcess) {
        std::cout << "[-] Failed to open process" << std::endl;
        return false;
    }
    std::cout << "[+] Process opened" << std::endl;

    std::ifstream file(dllPath, std::ios::binary | std::ios::ate);
    if (!file) {
        std::cout << "[-] Failed to open DLL" << std::endl;
        CloseHandle(hProcess);
        return false;
    }

    auto fileSize = file.tellg();
    std::vector<BYTE> fileBuffer(fileSize);
    file.seekg(0, std::ios::beg);
    file.read(reinterpret_cast<char*>(fileBuffer.data()), fileSize);
    file.close();
    std::cout << "[+] DLL loaded (" << fileSize << " bytes)" << std::endl;

    PIMAGE_DOS_HEADER pDosHeader = reinterpret_cast<PIMAGE_DOS_HEADER>(fileBuffer.data());
    if (pDosHeader->e_magic != IMAGE_DOS_SIGNATURE) {
        std::cout << "[-] Invalid DOS signature" << std::endl;
        CloseHandle(hProcess);
        return false;
    }

    PIMAGE_NT_HEADERS pNtHeaders = reinterpret_cast<PIMAGE_NT_HEADERS>(fileBuffer.data() + pDosHeader->e_lfanew);
    if (pNtHeaders->Signature != IMAGE_NT_SIGNATURE) {
        std::cout << "[-] Invalid NT signature" << std::endl;
        CloseHandle(hProcess);
        return false;
    }
    std::cout << "[+] PE validated" << std::endl;

    LPVOID pTargetBase = VirtualAllocEx(hProcess, nullptr, pNtHeaders->OptionalHeader.SizeOfImage,
                                        MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!pTargetBase) {
        std::cout << "[-] Failed to allocate memory" << std::endl;
        CloseHandle(hProcess);
        return false;
    }
    std::cout << "[+] Memory allocated at: 0x" << std::hex << pTargetBase << std::dec << std::endl;

    WriteProcessMemory(hProcess, pTargetBase, fileBuffer.data(), pNtHeaders->OptionalHeader.SizeOfHeaders, nullptr);

    PIMAGE_SECTION_HEADER pSectionHeader = IMAGE_FIRST_SECTION(pNtHeaders);
    for (WORD i = 0; i < pNtHeaders->FileHeader.NumberOfSections; i++, pSectionHeader++) {
        if (pSectionHeader->SizeOfRawData) {
            WriteProcessMemory(hProcess,
                             static_cast<BYTE*>(pTargetBase) + pSectionHeader->VirtualAddress,
                             fileBuffer.data() + pSectionHeader->PointerToRawData,
                             pSectionHeader->SizeOfRawData,
                             nullptr);
        }
    }
    std::cout << "[+] Sections written" << std::endl;

    HMODULE hKernel32 = GetModuleHandleA("kernel32.dll");
    
    MANUAL_MAPPING_DATA mmd = {};
    mmd.imageBase = pTargetBase;
    mmd.ntHeadersOffset = pDosHeader->e_lfanew;
    
    DWORD relocRVA = pNtHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC].VirtualAddress;
    DWORD relocSize = pNtHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC].Size;
    mmd.baseRelocationOffset = (relocRVA && relocSize) ? relocRVA : 0;
    
    DWORD importRVA = pNtHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    DWORD importSize = pNtHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].Size;
    mmd.importDescriptorOffset = (importRVA && importSize) ? importRVA : 0;
    
    mmd.fnLoadLibraryA = reinterpret_cast<MANUAL_MAPPING_DATA::f_LoadLibraryA>(
        GetProcAddress(hKernel32, "LoadLibraryA"));
    mmd.fnGetProcAddress = reinterpret_cast<MANUAL_MAPPING_DATA::f_GetProcAddress>(
        GetProcAddress(hKernel32, "GetProcAddress"));
    mmd.debugStage = 0;
    mmd.isInitialized = FALSE;
    
    std::cout << "[+] LoadLibraryA: 0x" << std::hex << (void*)mmd.fnLoadLibraryA << std::dec << std::endl;
    std::cout << "[+] GetProcAddress: 0x" << std::hex << (void*)mmd.fnGetProcAddress << std::dec << std::endl;
    
    std::cout << "[*] NT Headers offset: 0x" << std::hex << mmd.ntHeadersOffset << std::dec << std::endl;
    
    if (mmd.baseRelocationOffset) {
        std::cout << "[+] Reloc offset: 0x" << std::hex << mmd.baseRelocationOffset << std::dec << std::endl;
    } else {
        std::cout << "[*] No relocations (DLL may be statically linked)" << std::endl;
    }
    
    if (mmd.importDescriptorOffset) {
        std::cout << "[+] Import offset: 0x" << std::hex << mmd.importDescriptorOffset << std::dec << std::endl;
    } else {
        std::cout << "[!] WARNING: No imports!" << std::endl;
    }

    // ПРАВИЛЬНОЕ вычисление размера shellcode
    SIZE_T shellcodeSize = reinterpret_cast<DWORD_PTR>(ShellcodeEnd) - reinterpret_cast<DWORD_PTR>(Shellcode);
    
    // Проверяем что размер адекватный
    if (shellcodeSize == 0) {
        std::cout << "[!] WARNING: Shellcode size is 0 - functions may be reordered!" << std::endl;
        shellcodeSize = 2048; // Используем безопасный размер
    }
    
    if (shellcodeSize > 4096 || shellcodeSize < 0) {
        std::cout << "[!] WARNING: Shellcode size invalid: " << shellcodeSize << std::endl;
        std::cout << "[!] ShellcodeEnd() placed before Shellcode() by compiler" << std::endl;
        std::cout << "[*] Using safe fixed size: 2048 bytes" << std::endl;
        shellcodeSize = 2048;
    }
    
    std::cout << "[*] Shellcode size: " << shellcodeSize << " bytes" << std::endl;
    
    // ОТЛАДКА: Проверяем что функция начинается с правильных инструкций
    BYTE* pShellcodeBytes = reinterpret_cast<BYTE*>(Shellcode);
    std::cout << "[DEBUG] First bytes of shellcode: ";
    for (int i = 0; i < 16 && i < shellcodeSize; i++) {
        printf("%02X ", pShellcodeBytes[i]);
    }
    std::cout << std::endl;
    
    // Проверяем что это не JMP thunk
    if (pShellcodeBytes[0] == 0xE9) {
        std::cout << "[!] CRITICAL ERROR: Shellcode starts with JMP (0xE9)!" << std::endl;
        std::cout << "[!] This is a JMP thunk from incremental linking!" << std::endl;
        std::cout << "[!] INCREMENTAL:NO is not applied correctly!" << std::endl;
        std::cout << std::endl;
        std::cout << "[*] Solutions:" << std::endl;
        std::cout << "    1. Clean rebuild: del /s /q build && cmake -B build -A Win32 && cmake --build build --config Debug" << std::endl;
        std::cout << "    2. Or build in Release mode: cmake --build build --config Release" << std::endl;
        VirtualFreeEx(hProcess, pTargetBase, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        return false;
    }
    
    // Нормальный код должен начинаться с пролога функции
    // 55 = PUSH EBP (стандартный пролог x86)
    // 8B EC = MOV EBP, ESP
    // или другие инструкции, но НЕ JMP!
    if (pShellcodeBytes[0] != 0x55 && pShellcodeBytes[0] != 0x8B && pShellcodeBytes[0] != 0x56 && pShellcodeBytes[0] != 0x57) {
        std::cout << "[!] WARNING: Shellcode doesn't start with expected function prolog!" << std::endl;
        std::cout << "[!] First byte: 0x" << std::hex << (int)pShellcodeBytes[0] << std::dec << std::endl;
        std::cout << "[!] This may still be a thunk or optimized code" << std::endl;
    }

    LPVOID pMappingData = VirtualAllocEx(hProcess, nullptr, sizeof(MANUAL_MAPPING_DATA), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    WriteProcessMemory(hProcess, pMappingData, &mmd, sizeof(MANUAL_MAPPING_DATA), nullptr);

    LPVOID pShellcode = VirtualAllocEx(hProcess, nullptr, shellcodeSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    WriteProcessMemory(hProcess, pShellcode, (LPCVOID)Shellcode, shellcodeSize, nullptr);

    std::cout << "[*] Creating thread..." << std::endl;
    HANDLE hThread = CreateRemoteThread(hProcess, nullptr, 0, 
                                       reinterpret_cast<LPTHREAD_START_ROUTINE>(pShellcode),
                                       pMappingData, 0, nullptr);
    if (!hThread) {
        std::cout << "[-] Failed to create thread" << std::endl;
        VirtualFreeEx(hProcess, pShellcode, 0, MEM_RELEASE);
        VirtualFreeEx(hProcess, pMappingData, 0, MEM_RELEASE);
        VirtualFreeEx(hProcess, pTargetBase, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        return false;
    }

    std::cout << "[+] Thread created, waiting..." << std::endl;

    for (int i = 0; i < 100; i++) {
        DWORD exitCode = STILL_ACTIVE;
        GetExitCodeThread(hThread, &exitCode);
        
        if (exitCode != STILL_ACTIVE) {
            if (exitCode == 0) {
                std::cout << "[+] Shellcode completed successfully!" << std::endl;
            } else {
                std::cout << "[-] CRASHED! Exit code: 0x" << std::hex << exitCode << std::dec << std::endl;
                
                // Декодируем распространенные коды
                if (exitCode == 0xC0000005) {
                    std::cout << "[!] ACCESS_VIOLATION - invalid memory access in shellcode" << std::endl;
                    std::cout << "[!] Possible causes:" << std::endl;
                    std::cout << "    - Wrong relocation flags (x86 vs x64)" << std::endl;
                    std::cout << "    - Invalid offsets (ntHeaders, reloc, import)" << std::endl;
                    std::cout << "    - TLS callback crashed" << std::endl;
                    std::cout << "    - DllMain crashed" << std::endl;
                } else if (exitCode == 0xC0000409) {
                    std::cout << "[!] STACK_BUFFER_OVERRUN - security check failed" << std::endl;
                } else if (exitCode == 0xC000001D) {
                    std::cout << "[!] ILLEGAL_INSTRUCTION - invalid code executed" << std::endl;
                    std::cout << "[!] Shellcode may be incomplete or corrupted" << std::endl;
                }
            }
            break;
        }
        
        MANUAL_MAPPING_DATA check = {};
        ReadProcessMemory(hProcess, pMappingData, &check, sizeof(MANUAL_MAPPING_DATA), nullptr);
        
        // Показываем текущую стадию
        static DWORD lastStage = 0xFFFFFFFF;
        if (check.debugStage != lastStage) {
            lastStage = check.debugStage;
            
            if (lastStage == 0xDEAD) {
                std::cout << "    [DEBUG] EXCEPTION inside shellcode!" << std::endl;
            } else if (lastStage == 0xBAD0) {
                std::cout << "    [DEBUG] ERROR: Invalid imageBase pointer!" << std::endl;
            } else if (lastStage == 0xBAD1) {
                std::cout << "    [DEBUG] ERROR: Invalid DOS signature at imageBase!" << std::endl;
            } else if (lastStage == 0xBAD2) {
                std::cout << "    [DEBUG] ERROR: Invalid ntHeadersOffset!" << std::endl;
            } else if (lastStage == 0xBAD3) {
                std::cout << "    [DEBUG] ERROR: Invalid NT signature!" << std::endl;
            } else {
                const char* stages[] = {"Start", "Relocations", "Imports", "TLS", "DllMain", "Done"};
                if (lastStage <= 5) {
                    std::cout << "    [DEBUG] Stage " << lastStage << ": " << stages[lastStage] << std::endl;
                }
            }
        }
        
        if (check.isInitialized) {
            std::cout << "[+] Initialization flag set!" << std::endl;
            std::cout << "[+] DLL loaded successfully!" << std::endl;
            std::cout << "[*] Wait 5 seconds, then press INSERT in game" << std::endl;
            break;
        }
        
        Sleep(100);
        
        // Прогресс каждые 10 итераций
        if (i % 10 == 0 && i > 0) {
            std::cout << "    [*] Still waiting... (" << i << "/100)" << std::endl;
        }
    }

    CloseHandle(hThread);
    CloseHandle(hProcess);
    return true;
}

#pragma optimize("", off)
#pragma runtime_checks("", off)
#pragma code_seg(".shell")
void __stdcall ManualMap::Shellcode(MANUAL_MAPPING_DATA* pData) {
    // НЕ используем __try/__except - он не работает в удаленном процессе!
    
    if (!pData) {
        return;
    }

    // Стадия 0: Начало
    pData->debugStage = 0;
    
    BYTE* pBase = static_cast<BYTE*>(pData->imageBase);
    
    // ВАЖНО: Проверяем что imageBase валиден
    if (!pBase || (DWORD_PTR)pBase < 0x10000 || (DWORD_PTR)pBase > 0x7FFFFFFF) {
        pData->debugStage = 0xBAD0;
        pData->isInitialized = FALSE;
        return;
    }
    
    // Проверяем DOS signature ПЕРЕД чтением NT headers
    PIMAGE_DOS_HEADER pDos = reinterpret_cast<PIMAGE_DOS_HEADER>(pBase);
    if (pDos->e_magic != IMAGE_DOS_SIGNATURE) {
        pData->debugStage = 0xBAD1;
        pData->isInitialized = FALSE;
        return;
    }
    
    // Проверяем что смещение NT headers валидно
    if (pData->ntHeadersOffset == 0 || pData->ntHeadersOffset > 0x1000) {
        pData->debugStage = 0xBAD2;
        pData->isInitialized = FALSE;
        return;
    }
    
    // Вычисляем указатели из смещений
    PIMAGE_NT_HEADERS pNtHeaders = reinterpret_cast<PIMAGE_NT_HEADERS>(pBase + pData->ntHeadersOffset);
    
    // Проверяем NT signature
    if (pNtHeaders->Signature != IMAGE_NT_SIGNATURE) {
        pData->debugStage = 0xBAD3;
        pData->isInitialized = FALSE;
        return;
    }
    
    PIMAGE_OPTIONAL_HEADER pOptional = &pNtHeaders->OptionalHeader;

        // Стадия 1: Relocations
        pData->debugStage = 1;
    if (pData->baseRelocationOffset != 0) {
        PIMAGE_BASE_RELOCATION pReloc = reinterpret_cast<PIMAGE_BASE_RELOCATION>(pBase + pData->baseRelocationOffset);
        DWORD_PTR delta = reinterpret_cast<DWORD_PTR>(pBase) - pOptional->ImageBase;
        
        while (pReloc->VirtualAddress) {
            WORD* pRelocInfo = reinterpret_cast<WORD*>(pReloc + 1);
            DWORD count = (pReloc->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(WORD);

            for (DWORD i = 0; i < count; i++) {
                if (RELOC_FLAG(pRelocInfo[i])) {
                    DWORD_PTR* pPatch = reinterpret_cast<DWORD_PTR*>(pBase + pReloc->VirtualAddress + (pRelocInfo[i] & 0xFFF));
                    *pPatch += delta;
                }
            }

            pReloc = reinterpret_cast<PIMAGE_BASE_RELOCATION>(reinterpret_cast<BYTE*>(pReloc) + pReloc->SizeOfBlock);
        }
    }

    // Стадия 2: Imports
    pData->debugStage = 2;
    if (pData->importDescriptorOffset != 0) {
        PIMAGE_IMPORT_DESCRIPTOR pImport = reinterpret_cast<PIMAGE_IMPORT_DESCRIPTOR>(pBase + pData->importDescriptorOffset);

        while (pImport->Name) {
            char* szMod = reinterpret_cast<char*>(pBase + pImport->Name);
            HINSTANCE hDll = pData->fnLoadLibraryA(szMod);

            if (hDll) {
                ULONG_PTR* pThunkRef = reinterpret_cast<ULONG_PTR*>(pBase + pImport->OriginalFirstThunk);
                ULONG_PTR* pFuncRef = reinterpret_cast<ULONG_PTR*>(pBase + pImport->FirstThunk);

                if (!pThunkRef)
                    pThunkRef = pFuncRef;

                for (; *pThunkRef; pThunkRef++, pFuncRef++) {
                    if (IMAGE_SNAP_BY_ORDINAL(*pThunkRef)) {
                        *pFuncRef = reinterpret_cast<ULONG_PTR>(pData->fnGetProcAddress(hDll, reinterpret_cast<char*>(*pThunkRef & 0xFFFF)));
                    } else {
                        PIMAGE_IMPORT_BY_NAME pImportName = reinterpret_cast<PIMAGE_IMPORT_BY_NAME>(pBase + (*pThunkRef));
                        *pFuncRef = reinterpret_cast<ULONG_PTR>(pData->fnGetProcAddress(hDll, pImportName->Name));
                    }
                }
            }

            pImport++;
        }
    }

    // Стадия 3: TLS
    pData->debugStage = 3;
    
    // TLS Callbacks (КРИТИЧЕСКИ ВАЖНО для современных DLL!)
    DWORD tlsRVA = pOptional->DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS].VirtualAddress;
    DWORD tlsSize = pOptional->DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS].Size;
    
    if (tlsRVA != 0 && tlsSize != 0) {
        PIMAGE_TLS_DIRECTORY pTLS = reinterpret_cast<PIMAGE_TLS_DIRECTORY>(pBase + tlsRVA);
        
        // Проверяем что AddressOfCallBacks валиден
        if (pTLS->AddressOfCallBacks != 0) {
            // В x86 это прямой указатель, а не RVA!
            PIMAGE_TLS_CALLBACK* pCallback = reinterpret_cast<PIMAGE_TLS_CALLBACK*>(pTLS->AddressOfCallBacks);
            
            // ВАЖНО: Проверяем что указатель в диапазоне нашей DLL
            // (иначе это может быть старый адрес из оригинала)
            DWORD_PTR callbackAddr = reinterpret_cast<DWORD_PTR>(pCallback);
            DWORD_PTR baseAddr = reinterpret_cast<DWORD_PTR>(pBase);
            DWORD_PTR endAddr = baseAddr + pOptional->SizeOfImage;
            
            // Если адрес НЕ в нашем диапазоне, вычисляем как RVA
            if (callbackAddr < baseAddr || callbackAddr > endAddr) {
                pCallback = reinterpret_cast<PIMAGE_TLS_CALLBACK*>(pBase + (pTLS->AddressOfCallBacks - pOptional->ImageBase));
            }
            
            // Вызываем все TLS callbacks
            for (; pCallback && *pCallback; pCallback++) {
                (*pCallback)(pBase, DLL_PROCESS_ATTACH, nullptr);
            }
        }
    }

    // Стадия 4: DllMain
    pData->debugStage = 4;
    
    // DllMain
    using DllMain = BOOL(WINAPI*)(HINSTANCE, DWORD, LPVOID);
    DllMain dllMain = reinterpret_cast<DllMain>(pBase + pOptional->AddressOfEntryPoint);
    
    // Вызываем DllMain
    dllMain(reinterpret_cast<HINSTANCE>(pBase), DLL_PROCESS_ATTACH, nullptr);
    
    
    // Стадия 5: Готово
    pData->debugStage = 5;
    pData->isInitialized = TRUE;
}
#pragma code_seg()
#pragma runtime_checks("", restore)
#pragma optimize("", on)

__declspec(noinline) void ManualMap::ShellcodeEnd() {
    // Dummy function - маркер конца
    // ВАЖНО: volatile чтобы компилятор не выкинул
    volatile int x = 0;
    x++;
}

DWORD ManualMap::GetProcessIdByName(const std::string& processName) {
    DWORD processId = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    
    if (snapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32 processEntry;
        processEntry.dwSize = sizeof(PROCESSENTRY32);
        
        if (Process32First(snapshot, &processEntry)) {
            do {
                if (processName == processEntry.szExeFile) {
                    processId = processEntry.th32ProcessID;
                    break;
                }
            } while (Process32Next(snapshot, &processEntry));
        }
        
        CloseHandle(snapshot);
    }
    
    return processId;
}
