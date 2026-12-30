#include "session.hpp"
#include <bit>
#include <cstring>

namespace multi {
using namespace gun;

const ConnectionTable Session::connections{{}, dispatch};
const BrowserTable Session::browsers{{}, request};
const HostTable Session::hosts{{}, name, {}, property};

Session::Session(Api functions, const std::vector<Endpoint>& endpoints, Wrapper* wrapper,
                 const char* dll, GUID* guid, wchar_t* version)
    : api(functions), links(endpoints.size()), game(wrapper) {
    // DALib owns the game's original object. Only the extra wrappers live here.
    links.front().native = game;
    for (size_t i = 0; i < links.size(); ++i)
        api.construct(links[i].native, dll, guid, endpoints[i].host.c_str(), endpoints[i].port, version);
    methods = {game->methods->read, std::bit_cast<Delete>(&deleting)};
    expose();
}

void Session::expose() {
    primary = *game;
    game->methods = &methods;
    game->connection = &connection;
    const bool ready = std::any_of(links.begin(), links.end(), [](const Link& l) { return l.online; });
    game->host = ready ? &host : nullptr;
    game->browser = ready ? &browser : nullptr;
    if (ready) game->status = connected;
    else if (std::any_of(links.begin(), links.end(), [](const Link& l) { return l.native->status == 1; }))
        game->status = 1;
    links.front().native = &primary;
}

void Session::restore() {
    *game = primary;
    links.front().native = game;
}

Session* Session::find(Wrapper* wrapper) {
    auto* c = wrapper->connection;
    return c && c->table == &connections ? static_cast<Proxy<Connection>*>(c)->owner : nullptr;
}

Session::~Session() {
    restore();
    for (size_t i = 1; i < links.size(); ++i) api.destroy(links[i].native);
}

Wrapper* __fastcall Session::deleting(Wrapper* wrapper, void*, unsigned flags) {
    delete find(wrapper);
    return wrapper->methods->destroy(wrapper, flags);
}

void Session::update() {
    restore();
    for (auto& link : links) {
        api.update(link.native);
        const bool online = link.native->status == connected;
        if (link.online != online) {
            link.online = online;
            link.pending = link.publishing = false;
            if (online && reported) publish(link);
            if (online && browsing) {
                link.page = 0;
                query(link);
            }
        }
    }
    expose();
}

// A native refresh starts with page zero. The game also requests the next
// page synchronously inside Read. We already advance each source separately.
HRESULT WINAPI Session::request(Browser* b, DWORD view, DWORD page, DWORD, const wchar_t*, DWORD) {
    auto& s = *static_cast<Proxy<Browser>*>(b)->owner;
    if (s.delivering) return S_OK;
    if (view != 101 || page != 0) return E_INVALIDARG;
    s.seen.clear();
    s.browsing = s.needEnd = true;
    for (auto& link : s.links) {
        link.page = 0;
        link.pending = false;
        if (link.online) s.query(link);
    }
    return S_OK;
}

void Session::query(Link& link) {
    auto* b = link.native->browser;
    link.sent = api.now();
    link.pending = b && b->table->request(b, 101, link.page, 0, nullptr, 0) == S_OK;
    needEnd = true;
}

static std::wstring_view signature(const wchar_t* record) {
    // GameOpts = ports:maxPlayers:password:pvp:newPlayers:signature:id
    if (!record) return {};
    std::wstring_view rest(record);
    for (int i = 0; i < 5; ++i) {
        auto sep = rest.find(L':');
        if (sep == rest.npos) return {};
        rest.remove_prefix(sep + 1);
    }
    const auto sep = rest.find(L':');
    if (sep == rest.npos || sep + 1 == rest.size() || rest.substr(sep + 1) == L"-1") return {};
    return rest.substr(0, sep);
}

void Session::collect(Link& link, Reader* target, Message* message) {
    if (!link.pending || !message || !message->body || message->body->type != listPage) return;
    link.pending = false;
    auto page = *message->body;
    if (!page.populated || !page.count || !page.rows) return;

    std::vector<Entry*> unique;
    for (DWORD i = 0; i < page.count; ++i) {
        auto* row = page.rows[i];
        if (!row || !row->name || !row->description || !row->version || !row->address) continue;
        auto id = signature(row->options);
        if (id.empty()) continue;
        std::wstring key(id);
        for (auto& c : key)
            if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
        if (seen.insert(std::move(key)).second) unique.push_back(row);
    }
    if (!unique.empty()) {
        auto copy = *message;
        page.rows = unique.data();
        page.count = static_cast<DWORD>(unique.size());
        copy.body = &page;
        delivering = true;
        target->read(&copy);
        delivering = false;
    }
    // Even a page containing only duplicates may precede a unique entry.
    if (++link.page < 4096) query(link);
}

HRESULT WINAPI Session::Inbox::read(Message* message) {
    try {
        session.collect(source, target, message);
        return S_OK;
    } catch (...) {
        session.delivering = false;
        source.pending = false;
        return E_FAIL;
    }
}

HRESULT WINAPI Session::dispatch(Connection* c, Reader* target) {
    auto& s = *static_cast<Proxy<Connection>*>(c)->owner;
    for (auto& link : s.links) {
        if (auto* native = link.native->connection) {
            Inbox inbox(s, link, target);
            native->table->dispatch(native, &inbox);
        }
        if (link.pending && s.api.now() - link.sent >= 8000) link.pending = false;
    }
    // An empty page releases the client's refresh lock. A late connection
    // can start another batch even after all faster sources have finished.
    if (s.needEnd && std::none_of(s.links.begin(), s.links.end(), [](const Link& l) { return l.pending; })) {
        s.needEnd = false;
        Page end{};
        end.type = listPage;
        Message message{{}, &end};
        target->read(&message);
    }
    return S_OK;
}

void Session::publish(Link& link) {
    auto* h = link.native->host;
    link.publishing = h && h->table->name(h, serverName.c_str()) == S_OK;
    if (link.publishing) {
        h->table->property(h, 0, "GameOpts", options.c_str());
        h->table->property(h, 0, "GameDesc", description.c_str());
    }
}

HRESULT WINAPI Session::name(Host* h, const wchar_t* value) {
    auto& s = *static_cast<Proxy<Host>*>(h)->owner;
    if (!value) return E_INVALIDARG;
    try {
        s.serverName = value;
        s.reported = false;
        for (auto& link : s.links) {
            auto* real = link.native->host;
            link.publishing = link.online && real && real->table->name(real, value) == S_OK;
        }
        return S_OK;
    } catch (...) { return E_OUTOFMEMORY; }
}

HRESULT WINAPI Session::property(Host* h, DWORD selector, const char* key, const wchar_t* value) {
    auto& s = *static_cast<Proxy<Host>*>(h)->owner;
    if (!key || !value) return E_INVALIDARG;
    try {
        if (!strcmp(key, "GameOpts")) s.options = value;
        if (!strcmp(key, "GameDesc")) {
            s.description = value;
            s.reported = true;
        }
        for (auto& link : s.links) {
            auto* real = link.native->host;
            if (link.publishing) real->table->property(real, selector, key, value);
        }
        return S_OK;
    } catch (...) { return E_OUTOFMEMORY; }
}
} // namespace multi
