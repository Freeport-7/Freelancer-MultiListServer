#include "stub.hpp"
#include <fstream>
#include <filesystem>

int main(int argc, char** argv) {
    if (argc != 2 || !LoadLibraryA(argv[1])) return 1;
    GUID id{};
    auto ini = std::filesystem::path(argv[0]).parent_path() / "freelancer.ini";
    if (std::filesystem::exists(ini)) return 2;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::filesystem::remove(path); }
    } cleanup{ini};
    {
        CGunWrapper untouched("", id, "native", 1111, nullptr);
        if (untouched.port != 1111 || liveWrappers() != 1) return 3;
    }
    std::ofstream(ini) << "[ListServer]\nhostname=one\n";
    {
        CGunWrapper single("", id, "one", 28810, nullptr);
        single.Update();
        if (single.port != 2300 || single.status != 2 || liveWrappers() != 1) return 4;
    }
    std::ofstream(ini) << "[ListServer]\nhostname=one\nport=2345\nhostname=two\nhostname=two\n";
    {
        CGunWrapper multiple("", id, "two", 2345, nullptr);
        multiple.Update();
        if (multiple.port != 2345 || multiple.status != 2 || liveWrappers() != 2) return 5;
    }
    return liveWrappers() == 0 ? 0 : 6;
}
