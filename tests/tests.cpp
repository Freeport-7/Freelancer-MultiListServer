#include "session.hpp"
#include <bit>
#include <cstdlib>
#include <iostream>
#include <sstream>

using namespace gun;
using namespace multi;

#define CHECK(expr) do { if (!(expr)) { std::cerr << __LINE__ << ": " #expr "\n"; std::exit(1); } } while (0)

namespace {
void config() {
    std::istringstream input(
        "\xef\xbb\xbf[ListServer]\r\n;;;hostname = hidden\r\nport=123\n"
        " hostname = FIRST.Example ; comment\nport=2400\n"
        "hostname=second.example\nhostname=first.example\nport=2400\n"
        "hostname=bad\nport=65536\nhostname=invalid\nport=20x\n"
        "hostname=invalid2\nport=-1\nhostname=empty\nport=\n"
        "hostname=no space\nhostname=zero\nport=0\n"
        "[Other]\nhostname=ignored\n[LISTSERVER]\nHostName=first.example\n"
        "hostname=127.0.0.1\nport=65535\n");
    const std::vector<Endpoint> expected{{"first.example", 2400}, {"second.example", 2300},
                                         {"first.example", 2300}, {"127.0.0.1", 65535}};
    CHECK(parse(input) == expected);
    std::istringstream empty("[ListServer]\n;hostname=x\n");
    CHECK(parse(empty).empty());
}

struct Fake {
    struct Wire : Connection { Fake* self; };
    struct View : Browser { Fake* self; };
    struct Report : Host { Fake* self; };
    static HRESULT WINAPI dispatch(Connection* c, Reader* r) {
        auto& f = *static_cast<Wire*>(c)->self;
        if (!f.waiting || f.silent) return S_OK;
        f.waiting = false;
        Page page{};
        page.type = listPage;
        Entry entry{{}, L"same name", L"desc", L"1", nullptr, L"127.0.0.1"};
        Entry* ptr = &entry;
        if (f.current < f.records.size()) {
            entry.options = f.records[f.current];
            page.populated = 1;
            page.count = 1;
            page.rows = &ptr;
        }
        Message msg{{}, &page};
        return r->read(&msg);
    }
    static HRESULT WINAPI request(Browser* b, DWORD view, DWORD page, DWORD, const wchar_t*, DWORD) {
        CHECK(view == 101);
        auto& f = *static_cast<View*>(b)->self;
        f.pages.push_back(page);
        f.current = page;
        f.waiting = true;
        return S_OK;
    }
    static HRESULT WINAPI name(Host* h, const wchar_t* text) {
        auto& f = *static_cast<Report*>(h)->self;
        f.names.emplace_back(text);
        return f.reject ? E_FAIL : S_OK;
    }
    static HRESULT WINAPI set(Host* h, DWORD selector, const char* key, const wchar_t* value) {
        CHECK(selector == 0);
        auto& f = *static_cast<Report*>(h)->self;
        f.keys.emplace_back(key);
        f.values.emplace_back(value);
        return S_OK;
    }

    static inline const ConnectionTable connections{{}, dispatch};
    static inline const BrowserTable views{{}, request};
    static inline const HostTable reports{{}, name, {}, set};
    Wire wire{{&connections}, this};
    View view{{&views}, this};
    Report report{{&reports}, this};
    std::vector<const wchar_t*> records;
    std::vector<DWORD> pages;
    std::vector<std::wstring> names, values;
    std::vector<std::string> keys;
    DWORD current = 0;
    int status = connected;
    bool waiting = false, reject = false, silent = false, destroyed = false;
};

struct Fixture {
    static inline DWORD clock = 0;
    static DWORD WINAPI now() { return clock; }
    Fake endpoints[3];
    Wrapper game{};
    static inline Fixture* current;
    static Wrapper* __fastcall remove(Wrapper* w, void*, unsigned flags) {
        CHECK(flags == 1);
        destroy(w, nullptr);
        return w;
    }
    static Wrapper* __fastcall construct(Wrapper* w, void*, const char*, GUID*, const char*, DWORD port, wchar_t*) {
        static const Methods methods{nullptr, std::bit_cast<Delete>(&remove)};
        CHECK(port >= 2300 && port <= 2302);
        w->methods = &methods;
        w->port = port;
        w->connection = &current->endpoints[port - 2300].wire;
        return w;
    }
    static void __fastcall update(Wrapper* w, void*) {
        auto& f = current->endpoints[w->port - 2300];
        CHECK(w->connection == &f.wire);
        w->status = f.status;
        w->browser = &f.view;
        w->host = &f.report;
    }
    static void __fastcall destroy(Wrapper* w, void*) {
        auto& f = current->endpoints[w->port - 2300];
        CHECK(!f.destroyed && w->connection == &f.wire);
        f.destroyed = true;
    }
    Fixture() {
        current = this;
        Api api{std::bit_cast<Construct>(&construct), std::bit_cast<Update>(&update), std::bit_cast<Destroy>(&destroy)};
        api.now = now;
        new Session(api, {{"a", 2300}, {"b", 2301}, {"c", 2302}}, &game, nullptr, nullptr, nullptr);
    }
    void tick() { Session::find(&game)->update(); }
    ~Fixture() {
        game.methods->destroy(&game, 1);
        for (auto& f : endpoints) CHECK(f.destroyed);
    }
};

struct Client final : Reader {
    Wrapper& game;
    unsigned next = 0, rows = 0, ends = 0;
    explicit Client(Wrapper& w) : game(w) {}
    void ask() {
        auto* b = game.browser;
        CHECK(b->table->request(b, 101, next++, 0, nullptr, 0) == S_OK);
    }
    HRESULT WINAPI read(Message* msg) override {
        CHECK(msg->body->type == listPage);
        if (!msg->body->count) {
            next = 0;
            ++ends;
        } else {
            ask();
            rows += msg->body->count;
        }
        return S_OK;
    }
    void pump() {
        auto* c = game.connection;
        for (int i = 0; i < 6; ++i) CHECK(c->table->dispatch(c, this) == S_OK);
    }
};

void browse() {
    Fixture f;
    auto& [a, b, c] = f.endpoints;
    a.records = {L"2302:24:0:1:1:ABC:1", L"2302:24:0:1:1:xyz:2"};
    b.records = {L"2400:12:0:0:0:abc:99", L"bad", L"2400:12:0:0:0:def:3"};
    c.status = 1;
    c.records = {L"2302:24:0:1:1:xyz:2", L"2302:24:0:1:1:new:4"};
    f.tick();
    Client client(f.game);
    client.ask();
    client.pump();
    CHECK(client.rows == 3 && !client.next && client.ends == 1);
    CHECK(a.pages == std::vector<DWORD>({0, 1, 2}));
    CHECK(b.pages == std::vector<DWORD>({0, 1, 2, 3}));
    CHECK(c.pages.empty());
    c.status = connected;
    f.tick();
    client.pump();
    CHECK(client.rows == 4 && !client.next && client.ends == 2);
    a.status = 4;
    f.tick();
    CHECK(f.game.status == connected);
    client.ask();
    client.pump();
    CHECK(client.rows == 8 && client.ends == 3);
    CHECK(a.pages.size() == 3);
}

void firstUnavailable() {
    Fixture f;
    auto& [first, second, third] = f.endpoints;
    first.status = 4;  // failed
    second.status = 1; // still connecting
    third.status = 4;
    first.records = {L"2302:24:0:1:1:shared:1", L"2302:24:0:1:1:first:2"};
    second.records = {L"2302:24:0:1:1:shared:1", L"2302:24:0:1:1:second:3"};
    f.tick();
    CHECK(f.game.status == 1 && !f.game.browser);

    second.status = connected;
    f.tick();
    CHECK(f.game.status == connected && f.game.browser);
    Client client(f.game);
    client.ask();
    client.pump();
    CHECK(client.rows == 2 && client.ends == 1 && !client.next);
    CHECK(first.pages.empty() && third.pages.empty());
    CHECK(second.pages == std::vector<DWORD>({0, 1, 2}));

    // The first host retries while the user refreshes the working list.
    first.status = 1;
    f.tick();
    CHECK(f.game.status == connected);
    client.ask();
    client.pump();
    CHECK(client.rows == 4 && client.ends == 2 && !client.next);
    CHECK(first.pages.empty());

    // On recovery, only the previously unseen signature should be added.
    first.status = connected;
    f.tick();
    client.pump();
    CHECK(client.rows == 5 && client.ends == 3 && !client.next);
    CHECK(first.pages == std::vector<DWORD>({0, 1, 2}));
    CHECK(second.pages == std::vector<DWORD>({0, 1, 2, 0, 1, 2}));
}

void timeout() {
    Fixture f;
    f.endpoints[0].silent = true;
    f.endpoints[1].records = {L"2302:24:0:1:1:abc:1"};
    Fixture::clock = 0xfffffff0;
    f.tick();
    Client client(f.game);
    client.ask();
    client.pump();
    CHECK(client.rows == 1 && client.ends == 0);
    Fixture::clock += 8000;
    client.pump();
    CHECK(client.ends == 1 && !client.next);
    f.endpoints[0].silent = false;
    client.pump();
    CHECK(client.ends == 1);
    client.ask();
    client.pump();
    CHECK(client.rows == 2 && client.ends == 2);
}

void advertise() {
    Fixture f;
    auto& [a, b, c] = f.endpoints;
    a.status = 4;
    c.reject = true;
    f.tick();
    auto* h = f.game.host;
    CHECK(h && f.game.status == connected);
    h->table->name(h, L"Test");
    h->table->property(h, 0, "GameOpts", L"2302:24:0:1:1:ABC:1");
    h->table->property(h, 0, "GameDesc", L"Description");
    CHECK(a.names.empty() && c.values.empty());
    CHECK(b.keys == std::vector<std::string>({"GameOpts", "GameDesc"}));
    a.status = connected;
    f.tick();
    f.tick();
    CHECK(a.names == b.names && a.keys == b.keys && a.values == b.values);
    CHECK(a.names.size() == 1);
    b.status = 3;
    f.tick();
    b.status = connected;
    f.tick();
    CHECK(b.names.size() == 2 && b.values.size() == 4);
    CHECK(a.names.size() == 1);
}
} // namespace

int main() {
    config();
    browse();
    firstUnavailable();
    timeout();
    advertise();
    std::cout << "Configuration, browsing, reporting and teardown passed.\n";
}
