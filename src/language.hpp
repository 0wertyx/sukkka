#pragma once
#include "base.hpp"
#include <filesystem>
#include <optional>
namespace lingua {
using Row=std::array<std::wstring,4>;
struct Dictionary {
    std::vector<Row> rows;
    bool load(const std::filesystem::path& p);
    bool save(const std::filesystem::path& p) const;
    bool add(Row row);
    std::optional<std::wstring> lookup(Lang from, Lang to, std::wstring_view text) const;
};
std::filesystem::path dictionaryPath();
std::vector<std::wstring> suggest(Lang lang, const Tail& t, DWORD flags, const Dictionary& d);
}
