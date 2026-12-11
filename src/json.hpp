#pragma once
#include <optional>
#include <string>
#include <string_view>
namespace lingua::json {
std::string quote(std::wstring_view s);
// Parses the entire JSON document, returning only the requested top-level string.
std::optional<std::wstring> field(std::string_view document,std::string_view key);
}
