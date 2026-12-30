#pragma once

#include <algorithm>
#include <charconv>
#include <istream>
#include <string>
#include <string_view>
#include <vector>

namespace multi {
struct Endpoint {
    std::string host;
    unsigned port = 2300;
    bool operator==(const Endpoint&) const = default;
};

inline std::string_view trim(std::string_view s) {
    constexpr auto space = " \t\r\n";
    const auto start = s.find_first_not_of(space);
    return start == s.npos ? std::string_view{} : s.substr(start, s.find_last_not_of(space) - start + 1);
}

inline std::vector<Endpoint> parse(std::istream& input) {
    std::vector<Endpoint> result;
    bool inside = false;
    Endpoint pending;
    auto finish = [&] {
        if (!pending.host.empty() && pending.port &&
            std::find(result.begin(), result.end(), pending) == result.end())
            result.push_back(pending);
        pending = {};
    };

    std::string line;
    while (std::getline(input, line)) {
        if (line.starts_with("\xef\xbb\xbf")) line.erase(0, 3);
        for (char& c : line)
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        auto s = trim(std::string_view(line).substr(0, line.find(';')));
        if (s.empty()) continue;
        if (s.front() == '[') {
            finish();
            inside = s == "[listserver]";
            continue;
        }
        const auto eq = s.find('=');
        if (!inside || eq == s.npos) continue;
        const auto key = trim(s.substr(0, eq));
        const auto value = trim(s.substr(eq + 1));
        if (key == "hostname") {
            finish();
            if (value.size() <= 253 && value.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-._") == value.npos)
                pending.host = value;
        } else if (key == "port" && !pending.host.empty()) {
            unsigned port = 0;
            pending.port = 0;
            if (value.empty()) continue;
            const auto end = value.data() + value.size();
            const auto [ptr, error] = std::from_chars(value.data(), end, port);
            if (error == std::errc{} && ptr == end && port <= 65535) pending.port = port;
        }
    }
    finish();
    return result;
}
} // namespace multi
