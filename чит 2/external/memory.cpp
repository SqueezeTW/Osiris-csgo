#include "pch.hpp"
#include "memory.hpp"

typedef LONG NTSTATUS;
#define NT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)

using NtReadVirtualMemoryFn  = NTSTATUS(NTAPI*)(HANDLE, PVOID, PVOID,   ULONG, PULONG);
using NtWriteVirtualMemoryFn = NTSTATUS(NTAPI*)(HANDLE, PVOID, LPCVOID, ULONG, PULONG);
using NtQuerySystemInformationFn = NTSTATUS(NTAPI*)(ULONG, PVOID, ULONG, PULONG);

// ─── nt function cache ────────────────────────────────────────────────────────

static NtReadVirtualMemoryFn      g_NtRead        = nullptr;
static NtWriteVirtualMemoryFn     g_NtWrite       = nullptr;
static NtQuerySystemInformationFn g_NtQuerySysInfo = nullptr;

static void init_nt_functions()
{
    static bool initialised = false;
    if (initialised) return;

    // xorstr'd so neither "ntdll.dll" nor the Nt* function names appear as
    // plaintext in .rdata — consistent with the dynamic-import approach used
    // for psapi in get_module().
    const auto ntdll = GetModuleHandleW(xorstr(L"ntdll.dll"));
    if (ntdll)
    {
        g_NtRead        = reinterpret_cast<NtReadVirtualMemoryFn>     (GetProcAddress(ntdll, xorstr("NtReadVirtualMemory")));
        g_NtWrite       = reinterpret_cast<NtWriteVirtualMemoryFn>    (GetProcAddress(ntdll, xorstr("NtWriteVirtualMemory")));
        g_NtQuerySysInfo = reinterpret_cast<NtQuerySystemInformationFn>(GetProcAddress(ntdll, xorstr("NtQuerySystemInformation")));
    }
    initialised = true;
}

// ─── memory_compare ───────────────────────────────────────────────────────────

bool c_memory::memory_compare(const std::uint8_t* bData, const std::uint8_t* bMask, const char* szMask)
{
    for (; *szMask; ++szMask, ++bData, ++bMask)
        if (*szMask == 'x' && *bData != *bMask)
            return false;
    return *szMask == '\0';
}

// ─── attach / unload ──────────────────────────────────────────────────────────
//
// USER-MODE BOUNDARY — read this before trying to "harden" the module further:
//
//   The PID lookup below is quiet: it uses NtQuerySystemInformation, so there
//   is no CreateToolhelp32Snapshot and no FindWindowW on the game's window
//   class here.
//
//   OpenProcess(), however, is the one step this User-Mode cheat cannot hide.
//   Kernel-mode anticheats (EAC, BattlEye, Vanguard) register
//   ObRegisterCallbacks and observe every Handle opened to the game process.
//   An unknown, unsigned .exe requesting PROCESS_VM_READ/WRITE on the game is,
//   by itself, a reliable detection signal. No userspace rewrite silences it.
//   Real mitigations are Handle hijacking from a trusted process or a kernel
//   driver — both outside the scope of this module. We keep the access mask
//   minimal and accept the trade-off.

bool c_memory::attach(std::wstring_view process_name)
{
    init_nt_functions();

    if (process_name.empty() || !g_NtQuerySysInfo)
        return false;

    // Minimal subset of SYSTEM_PROCESS_INFORMATION (phnt layout; valid Win7+).
    // We only need NextEntryOffset, ImageName and UniqueProcessId. Defined as
    // a function-local struct so its layout is computed by the compiler and
    // matches the OS on both x86 and x64 automatically.
    struct SYSTEM_PROCESS_INFORMATION
    {
        ULONG          NextEntryOffset;
        ULONG          NumberOfThreads;
        LARGE_INTEGER  WorkingSetPrivateSize;
        ULONG          HardTriggerCount;
        ULONG          NumberOfThreadsHighWatermark;
        ULONGLONG      CycleTime;
        LARGE_INTEGER  CreateTime;
        LARGE_INTEGER  UserTime;
        LARGE_INTEGER  KernelTime;
        UNICODE_STRING  ImageName;
        LONG           BasePriority;
        HANDLE         UniqueProcessId;
    };

    // Grow the buffer until NtQuerySystemInformation accepts it.
    constexpr NTSTATUS STATUS_INFO_LENGTH_MISMATCH = static_cast<NTSTATUS>(0xC0000004L);
    constexpr ULONG    SystemProcessInformation   = 5;

    std::vector<std::uint8_t> buffer(0x10000);
    NTSTATUS status = STATUS_INFO_LENGTH_MISMATCH;
    for (int attempt = 0; attempt < 6; ++attempt)
    {
        ULONG ret_len = 0;
        status = g_NtQuerySysInfo(SystemProcessInformation,
                                  buffer.data(),
                                  static_cast<ULONG>(buffer.size()),
                                  &ret_len);
        if (NT_SUCCESS(status))
            break;
        if (status != STATUS_INFO_LENGTH_MISMATCH)
            return false;
        buffer.resize(buffer.size() * 2);
    }
    if (!NT_SUCCESS(status))
        return false;

    // Case-insensitive ASCII compare (process image names are ASCII).
    auto iequals = [](std::wstring_view a, std::wstring_view b) -> bool
    {
        if (a.size() != b.size())
            return false;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            const wchar_t ca = (a[i] >= L'A' && a[i] <= L'Z') ? static_cast<wchar_t>(a[i] + 32) : a[i];
            const wchar_t cb = (b[i] >= L'A' && b[i] <= L'Z') ? static_cast<wchar_t>(b[i] + 32) : b[i];
            if (ca != cb)
                return false;
        }
        return true;
    };

    DWORD pid = 0;
    auto entry = reinterpret_cast<SYSTEM_PROCESS_INFORMATION*>(buffer.data());
    while (entry)
    {
        if (entry->UniqueProcessId)
        {
            // ImageName.Length is in bytes and the buffer is not guaranteed
            // null-terminated, so build the view with an explicit length.
            const std::wstring_view name(
                entry->ImageName.Buffer,
                entry->ImageName.Length / sizeof(wchar_t));

            if (iequals(name, process_name))
            {
                pid = static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(entry->UniqueProcessId));
                break;
            }
        }

        if (entry->NextEntryOffset == 0)
            break;
        entry = reinterpret_cast<SYSTEM_PROCESS_INFORMATION*>(
            reinterpret_cast<std::uint8_t*>(entry) + entry->NextEntryOffset);
    }

    if (!pid)
        return false;

    // Minimal access mask: VM_READ + VM_WRITE + QUERY_INFORMATION.
    // (VM_OPERATION intentionally omitted — the NtWriteVirtualMemory path does
    //  not need it. See the USER-MODE BOUNDARY note above for why OpenProcess
    //  itself is the irreducible detection surface of an external cheat.)
    process_handle = OpenProcess(
        PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_QUERY_INFORMATION,
        FALSE, pid);
    if (!process_handle)
        return false;

    process_id = pid;
    attached   = true;
    return true;
}

bool c_memory::unload()
{
    if (process_handle && process_handle != INVALID_HANDLE_VALUE)
    {
        CloseHandle(process_handle);
        process_handle = nullptr;
    }
    process_id = 0;
    attached   = false;
    return true;
}

// ─── read / write ─────────────────────────────────────────────────────────────

bool c_memory::read(std::uintptr_t dw_address, LPVOID lp_buffer, std::uintptr_t dw_size) const
{
    if (!process_handle || !dw_address || !lp_buffer)
        return false;

    if (g_NtRead)
    {
        ULONG bytes_read = 0;
        const NTSTATUS status = g_NtRead(
            process_handle,
            reinterpret_cast<PVOID>(dw_address),
            lp_buffer,
            static_cast<ULONG>(dw_size),
            &bytes_read);
        return NT_SUCCESS(status) && bytes_read == static_cast<ULONG>(dw_size);
    }

    SIZE_T bytes_read = 0;
    return ReadProcessMemory(process_handle,
                             reinterpret_cast<LPCVOID>(dw_address),
                             lp_buffer, dw_size, &bytes_read)
           && bytes_read == dw_size;
}

bool c_memory::write(std::uintptr_t dw_address, LPCVOID lp_buffer, std::uintptr_t dw_size) const
{
    if (!process_handle || !dw_address || !lp_buffer)
        return false;

    if (g_NtWrite)
    {
        ULONG bytes_written = 0;
        const NTSTATUS status = g_NtWrite(
            process_handle,
            reinterpret_cast<PVOID>(dw_address),
            lp_buffer,
            static_cast<ULONG>(dw_size),
            &bytes_written);
        return NT_SUCCESS(status) && bytes_written == static_cast<ULONG>(dw_size);
    }

    SIZE_T bytes_written = 0;
    return WriteProcessMemory(process_handle,
                              reinterpret_cast<LPVOID>(dw_address),
                              lp_buffer, dw_size, &bytes_written)
           && bytes_written == dw_size;
}

// ─── get_module ───────────────────────────────────────────────────────────────
// Uses EnumProcessModulesEx (psapi) instead of CreateToolhelp32Snapshot.
// Toolhelp snapshots are a known detection vector — psapi is significantly
// quieter and harder for anticheats to intercept.

bool c_memory::get_module(std::wstring_view mod, std::pair<std::uintptr_t, std::uintptr_t>& data)
{
    data = {};
    if (!process_handle)
        return false;

    // Lazy-resolve EnumProcessModulesEx and GetModuleInformation from psapi
    // via GetProcAddress so that psapi.dll isn't listed in our import table.
    using EnumProcessModulesExFn = BOOL(WINAPI*)(HANDLE, HMODULE*, DWORD, LPDWORD, DWORD);
    using GetModuleFileNameExWFn = DWORD(WINAPI*)(HANDLE, HMODULE, LPWSTR, DWORD);
    using GetModuleInformationFn = BOOL(WINAPI*)(HANDLE, HMODULE, LPMODULEINFO, DWORD);

    static EnumProcessModulesExFn pEnumMods   = nullptr;
    static GetModuleFileNameExWFn pGetFileName = nullptr;
    static GetModuleInformationFn pGetModInfo  = nullptr;

    static bool resolved = false;
    if (!resolved)
    {
        // psapi functions are also exposed by kernel32 on Win7+, but
        // loading psapi.dll directly is fine and avoids ambiguity.
        const HMODULE psapi = LoadLibraryW(xorstr(L"psapi.dll"));
        if (psapi)
        {
            pEnumMods    = reinterpret_cast<EnumProcessModulesExFn>(GetProcAddress(psapi, xorstr("EnumProcessModulesEx")));
            pGetFileName = reinterpret_cast<GetModuleFileNameExWFn>(GetProcAddress(psapi, xorstr("GetModuleFileNameExW")));
            pGetModInfo  = reinterpret_cast<GetModuleInformationFn> (GetProcAddress(psapi, xorstr("GetModuleInformation")));
        }
        resolved = true;
    }

    if (!pEnumMods || !pGetFileName || !pGetModInfo)
        return false;

    // First call: get the required buffer size
    DWORD bytes_needed = 0;
    pEnumMods(process_handle, nullptr, 0, &bytes_needed, LIST_MODULES_ALL);
    if (!bytes_needed)
        return false;

    std::vector<HMODULE> modules(bytes_needed / sizeof(HMODULE));
    DWORD bytes_returned = 0;
    if (!pEnumMods(process_handle, modules.data(),
                   static_cast<DWORD>(modules.size() * sizeof(HMODULE)),
                   &bytes_returned, LIST_MODULES_ALL))
        return false;

    const DWORD module_count = bytes_returned / sizeof(HMODULE);

    for (DWORD i = 0; i < module_count; ++i)
    {
        wchar_t name[MAX_PATH]{};
        if (!pGetFileName(process_handle, modules[i], name, MAX_PATH))
            continue;

        // name is a full path — extract just the filename for comparison
        const std::wstring_view full_path(name);
        const auto slash = full_path.find_last_of(L"/\\");
        const std::wstring_view filename = (slash == std::wstring_view::npos)
                                         ? full_path
                                         : full_path.substr(slash + 1);

        if (filename != mod)
            continue;

        MODULEINFO mi{};
        if (!pGetModInfo(process_handle, modules[i], &mi, sizeof(mi)))
            break;

        data.first  = reinterpret_cast<std::uintptr_t>(mi.lpBaseOfDll);
        data.second = static_cast<std::uintptr_t>(mi.SizeOfImage);
        return true;
    }

    return false;
}

// ─── read_chain ───────────────────────────────────────────────────────────────

// Fix #3: каждый уровень (включая последний) разыменовывается.
// Функция возвращает финальное значение по цепочке указателей,
// а не адрес последней ячейки.
std::uintptr_t c_memory::read_chain(std::uintptr_t dw_address, const std::vector<std::uintptr_t>& offsets)
{
    std::uintptr_t current = dw_address;

    for (const auto& offset : offsets)
    {
        if (!current)
            return 0;
        current = read<std::uintptr_t>(current + offset);
    }
    return current;
}

// ─── pattern_scan ─────────────────────────────────────────────────────────────

std::uintptr_t c_memory::pattern_scan(std::uintptr_t dll_base, const char* sig, const char* mask)
{
    if (!dll_base || !sig || !mask)
        return 0;

    std::call_once(grab_text_section_once, [&]()
    {
        IMAGE_DOS_HEADER dos{};
        if (!read(dll_base, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE)
            return;

        // Read only the file header to get NumberOfSections and SizeOfOptionalHeader
        IMAGE_FILE_HEADER file_hdr{};
        if (!read(dll_base + dos.e_lfanew + sizeof(DWORD), &file_hdr, sizeof(file_hdr)))
            return;

        // Fix #4: read section headers directly from the target process at the
        // correct offset, instead of using IMAGE_FIRST_SECTION on a local copy
        // of IMAGE_NT_HEADERS (which would point into our own stack).
        const std::uintptr_t sections_offset =
            dll_base
            + dos.e_lfanew
            + sizeof(DWORD)                   // "PE\0\0" signature
            + sizeof(IMAGE_FILE_HEADER)
            + file_hdr.SizeOfOptionalHeader;

        const WORD num_sections = file_hdr.NumberOfSections;

        for (WORD i = 0; i < num_sections; ++i)
        {
            IMAGE_SECTION_HEADER sec{};
            if (!read(sections_offset + i * sizeof(IMAGE_SECTION_HEADER), &sec, sizeof(sec)))
                continue;

            if (!(sec.Characteristics & IMAGE_SCN_CNT_CODE))
                continue;

            section_base_addr = static_cast<std::uint32_t>(dll_base + sec.VirtualAddress);
            section_size      = sec.Misc.VirtualSize;

            cached_text_section = std::make_unique<std::uint8_t[]>(section_size);

            // Chunked fetch: read the .text section page-by-page instead of
            // issuing one multi-megabyte read. A single huge read of
            // executable memory is an anomaly kernel anticheats look for;
            // page-sized requests with a yield between them smear the spike.
            constexpr std::uint32_t page = 0x1000; // 4096 bytes
            std::uint32_t fetched = 0;
            bool ok = true;
            while (fetched < section_size)
            {
                const std::uint32_t chunk = (std::min)(page, section_size - fetched);
                if (!read(section_base_addr + fetched,
                          cached_text_section.get() + fetched,
                          chunk))
                {
                    ok = false;
                    break;
                }
                fetched += chunk;
                if (fetched < section_size)
                    Sleep(0); // yield to flatten the read burst
            }

            if (!ok)
            {
                cached_text_section.reset();
                section_base_addr = 0;
                section_size      = 0;
            }
            break;
        }
    });

    if (!cached_text_section || !section_size)
        return 0;

    const std::size_t mask_len = strlen(mask);
    for (std::uint32_t i = 0; i + mask_len <= section_size; ++i)
    {
        if (memory_compare(cached_text_section.get() + i,
                           reinterpret_cast<const std::uint8_t*>(sig),
                           mask))
        {
            return static_cast<std::uintptr_t>(section_base_addr + i);
        }
    }
    return 0;
}
