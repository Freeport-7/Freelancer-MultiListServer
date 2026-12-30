#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstddef>

// The 32-bit interfaces consumed by Freelancer and FLServer. Unused virtual
// slots are intentionally opaque. No game SDK or import library is required.
namespace gun {
struct Entry {
    DWORD reserved[2];
    const wchar_t *name, *description, *version, *options, *address;
};
struct Page {
    DWORD reserved;
    BYTE populated;
    BYTE pad[3];
    DWORD type;
    DWORD metadata[6];
    DWORD count;
    Entry** rows;
};
struct Message {
    DWORD reserved[4];
    Page* body;
};
struct Reader {
    virtual HRESULT WINAPI read(Message*) = 0;
};

struct Connection;
struct Browser;
struct Host;
struct ConnectionTable {
    FARPROC unused[8];
    HRESULT (WINAPI *dispatch)(Connection*, Reader*);
};
struct HostTable {
    FARPROC unused[3];
    HRESULT (WINAPI *name)(Host*, const wchar_t*);
    FARPROC gap[5];
    HRESULT (WINAPI *property)(Host*, DWORD, const char*, const wchar_t*);
};
struct BrowserTable {
    FARPROC unused[5];
    HRESULT (WINAPI *request)(Browser*, DWORD, DWORD, DWORD, const wchar_t*, DWORD);
};
struct Connection { const ConnectionTable* table; };
struct Host { const HostTable* table; };
struct Browser { const BrowserTable* table; };

struct Wrapper;
using Delete = Wrapper* (__thiscall*)(Wrapper*, unsigned);
struct Methods {
    HRESULT (WINAPI *read)(Wrapper*, Message*);
    Delete destroy;
};
struct Wrapper {
    const Methods* methods;
    HMODULE module;
    DWORD reserved;
    Connection* connection;
    Host* host;
    Browser* browser;
    int status;
    char* hostname;
    DWORD port;
    DWORD retry;
};

static_assert(sizeof(Wrapper) == 0x28 && offsetof(Wrapper, status) == 0x18);
static_assert(offsetof(Page, rows) == 0x28 && offsetof(Message, body) == 0x10);
static_assert(offsetof(Entry, options) == 0x14);

using Construct = Wrapper* (__thiscall*)(Wrapper*, const char*, GUID*, const char*, DWORD, wchar_t*);
using Update = void (__thiscall*)(Wrapper*);
using Destroy = void (__thiscall*)(Wrapper*);
inline constexpr int connected = 2;
inline constexpr DWORD listPage = 0x7204;
} // namespace gun
