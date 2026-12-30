#include "stub.hpp"

static int active = 0;
extern "C" TEST_API int liveWrappers() { return active; }

CGunWrapper::CGunWrapper(const char*, GUID&, const char*, DWORD number, unsigned short*)
    : module(nullptr), reserved(0), connection(nullptr), host(nullptr), browser(nullptr),
      status(0), hostname(nullptr), port(number), retry(0) {
    ++active;
}
long WINAPI CGunWrapper::Read(void*) { return 0; }
CGunWrapper::~CGunWrapper() { --active; }
void CGunWrapper::Update() { status = port == 2300 ? 2 : 4; }
