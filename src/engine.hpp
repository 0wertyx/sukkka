#pragma once
#include "language.hpp"
#include <stop_token>
namespace lingua {
enum class Error { none, unavailable, http, malformed, missing, cancelled, timeout, invalid };
struct Result { Error error{};std::wstring text;DWORD status{}; };
Result translate(const Settings&,const Dictionary&,std::wstring_view,std::stop_token={});
const wchar_t* describe(Error);
}
