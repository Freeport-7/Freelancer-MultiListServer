#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#ifdef DALib_EXPORTS
#define TEST_API __declspec(dllexport)
#else
#define TEST_API __declspec(dllimport)
#endif

// Match the decorated x86 imports used by the game. Keep this test DLL in
// its own build directory so it never ends up next to a packaged plugin.
struct TEST_API CGunWrapper {
    CGunWrapper(const char*, GUID&, const char*, DWORD, unsigned short*);
    virtual long WINAPI Read(void*);
    virtual ~CGunWrapper();
    void Update();

    void* module;
    DWORD reserved;
    void* connection;
    void* host;
    void* browser;
    int status;
    const char* hostname;
    DWORD port;
    DWORD retry;
};
static_assert(sizeof(CGunWrapper) == 40);
extern "C" TEST_API int liveWrappers();
