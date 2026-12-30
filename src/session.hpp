#pragma once
#include "config.hpp"
#include "gun.hpp"
#include <unordered_set>

namespace multi {
struct Api {
    gun::Construct construct;
    gun::Update update;
    gun::Destroy destroy;
    decltype(&GetTickCount) now = GetTickCount;
};
class Session {
public:
    Session(Api api, const std::vector<Endpoint>& endpoints, gun::Wrapper* game,
            const char* dll, GUID* guid, wchar_t* version);
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    static Session* find(gun::Wrapper* game);
    void update();
private:
    template<class T> struct Proxy : T { Session* owner; };
    struct Link {
        gun::Wrapper storage{};
        gun::Wrapper* native = &storage;
        bool online = false;
        bool publishing = false;
        bool pending = false;
        DWORD sent = 0;
        DWORD page = 0;
    };
    struct Inbox final : gun::Reader {
        Session& session;
        Link& source;
        gun::Reader* target;
        Inbox(Session& s, Link& l, gun::Reader* r) : session(s), source(l), target(r) {}
        HRESULT WINAPI read(gun::Message*) override;
    };

    static HRESULT WINAPI dispatch(gun::Connection*, gun::Reader*);
    static HRESULT WINAPI request(gun::Browser*, DWORD, DWORD, DWORD, const wchar_t*, DWORD);
    static HRESULT WINAPI name(gun::Host*, const wchar_t*);
    static HRESULT WINAPI property(gun::Host*, DWORD, const char*, const wchar_t*);
    static gun::Wrapper* __fastcall deleting(gun::Wrapper*, void*, unsigned);
    static const gun::ConnectionTable connections;
    static const gun::BrowserTable browsers;
    static const gun::HostTable hosts;
    void expose();
    void restore();
    void query(Link&);
    void publish(Link&);
    void collect(Link&, gun::Reader*, gun::Message*);

    Api api;
    std::vector<Link> links;
    gun::Wrapper* game;
    gun::Wrapper primary{};
    gun::Methods methods{};
    Proxy<gun::Connection> connection{{&connections}, this};
    Proxy<gun::Browser> browser{{&browsers}, this};
    Proxy<gun::Host> host{{&hosts}, this};
    bool browsing = false;
    bool delivering = false;
    bool needEnd = false;
    std::unordered_set<std::wstring> seen;
    std::wstring serverName, options, description;
    bool reported = false;
};
} // namespace multi
