#pragma once
#include "base.hpp"
#include <optional>
namespace lingua::bridge {
inline constexpr wchar_t shellClass[]=L"Lingua.Broker.1",tipClass[]=L"Lingua.Context.1";
inline constexpr UINT reload=WM_APP+112, cancel=WM_APP+113;
enum class Kind:uint32_t { capture=1, selection, suggestions, live, replace, revoke, denied, applied };
struct Header { uint32_t version=1;Kind kind{}; GUID ticket{}; RECT anchor{};uint32_t count=0,previous=0; };
static_assert(sizeof(Header)==48);
struct Message {Header h;std::wstring text,previous;};
HWND broker();HWND focusedTip();bool foregroundThread(HWND endpoint);
bool trustedBroker(HWND hwnd,HMODULE self);
bool send(HWND from,HWND to,const Message& m);
std::optional<Message> decode(const COPYDATASTRUCT* d);
}
