#include "session.hpp"
#include <bit>
#include <filesystem>
#include <fstream>

namespace {
using namespace gun;
multi::Api api{};
wchar_t exePath[MAX_PATH]{};

Wrapper* __fastcall construct(Wrapper* game, void*, const char* dll, GUID* guid,
                              const char* hostname, DWORD port, wchar_t* version) {
    try {
        std::ifstream input(std::filesystem::path(exePath).parent_path() / L"freelancer.ini");
        const auto endpoints = multi::parse(input);
        if (!input.bad() && !endpoints.empty()) {
            if (endpoints.size() == 1) {
                const auto& first = endpoints.front();
                return api.construct(game, dll, guid, first.host.c_str(), first.port, version);
            }
            // The instance owns the session until either destructor path runs.
            new multi::Session(api, endpoints, game, dll, guid, version);
            return game;
        }
    } catch (...) {
        OutputDebugStringA("MultiListServer: configuration unavailable, using native settings.\n");
    }
    return api.construct(game, dll, guid, hostname, port, version);
}

void __fastcall update(Wrapper* game, void*) {
    if (auto* session = multi::Session::find(game)) session->update();
    else api.update(game);
}

void __fastcall destroy(Wrapper* game, void*) {
    delete multi::Session::find(game);
    api.destroy(game);
}

struct Import {
    FARPROC original;
    FARPROC replacement;
    FARPROC* slot = nullptr;

    bool write(FARPROC value) const {
        DWORD old;
        if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) return false;
        *slot = value;
        VirtualProtect(slot, sizeof(*slot), old, &old);
        return true;
    }
};

// Resolve the executable's three DALib imports by current address. If any
// has already been redirected, leave the whole set alone.
bool install(HMODULE self) {
    auto* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    auto lib = GetModuleHandleW(L"DALib.dll");
    const auto length = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    if (!lib || !length || length >= MAX_PATH) return false;
    auto* filename = wcsrchr(exePath, L'\\');
    if (!filename || (_wcsicmp(filename + 1, L"Freelancer.exe") &&
                      _wcsicmp(filename + 1, L"FLServer.exe"))) return false;

    Import imports[] = {
        {GetProcAddress(lib, "??0CGunWrapper@@QAE@PBDAAU_GUID@@0KPAG@Z"), std::bit_cast<FARPROC>(&construct)},
        {GetProcAddress(lib, "?Update@CGunWrapper@@QAEXXZ"), std::bit_cast<FARPROC>(&update)},
        {GetProcAddress(lib, "??1CGunWrapper@@UAE@XZ"), std::bit_cast<FARPROC>(&destroy)}
    };
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    auto dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return false;
    auto* desc = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress);
    for (; desc->Name; ++desc) {
        if (_stricmp(reinterpret_cast<const char*>(base + desc->Name), "DALib.dll")) continue;
        auto* slot = reinterpret_cast<FARPROC*>(base + desc->FirstThunk);
        for (; *slot; ++slot)
            for (auto& i : imports)
                if (*slot == i.original) i.slot = slot;
    }
    for (const auto& i : imports)
        if (!i.slot) return false;

    api = {std::bit_cast<Construct>(imports[0].original), std::bit_cast<Update>(imports[1].original),
           std::bit_cast<Destroy>(imports[2].original)};
    HMODULE pinned;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(self), &pinned)) return false;
    for (auto& i : imports) {
        if (i.write(i.replacement)) continue;
        for (auto& previous : imports)
            if (previous.slot != i.slot && *previous.slot == previous.replacement) previous.write(previous.original);
        return false;
    }
    return true;
}
} // namespace

BOOL WINAPI DllMain(HMODULE self, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH && !install(self))
        OutputDebugStringA("MultiListServer: unsupported executable or DALib imports, inactive.\n");
    return TRUE;
}
