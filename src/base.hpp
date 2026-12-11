#pragma once
#include <windows.h>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace lingua {
enum class Lang : DWORD { en, ru, pl, uk };
enum class Engine : DWORD { ollama, libre, glossary };
enum class Theme : DWORD { system, light, dark };
inline constexpr DWORD Manual=1, Live=2, T9=4, Correct=8, Complete=16, Predict=32;
inline constexpr std::array codes{L"en",L"ru",L"pl",L"uk"};
inline constexpr std::array names{L"English",L"Русский",L"Polski",L"Українська"};
inline constexpr std::array prompts{L"English",L"Russian",L"Polish",L"Ukrainian"};
inline constexpr size_t maxText=4096, maxContext=384;
struct Key { DWORD mods, vk; bool operator==(const Key&) const = default; };
struct Settings {
    DWORD version=1, flags=Manual|Correct|Complete|Predict;
    Lang source=Lang::en, target=Lang::ru;
    Engine engine=Engine::ollama; Theme theme=Theme::system;
    DWORD tint=RGB(80,175,195), opacity=78, effects=72;
    Key translate{MOD_CONTROL|MOD_SHIFT,'J'}, live{MOD_CONTROL|MOD_SHIFT,'L'}, t9{MOD_CONTROL|MOD_SHIFT,'K'};
    wchar_t model[96]=L"gemma3:4b";
    DWORD ollamaPort=11434, librePort=5000;
};
bool valid(const Settings& s);
Settings loadSettings();
bool saveSettings(const Settings& s);
std::wstring wide(std::string_view s);
std::string utf8(std::wstring_view s);
std::wstring lower(std::wstring_view s);
bool letter(wchar_t c);
bool wordChar(wchar_t c);
struct Tail { std::wstring previous, prefix; };
Tail tail(std::wstring_view s);
size_t liveSpan(std::wstring_view before, bool leftTruncated);
std::wstring trim(std::wstring_view s);
bool modelName(std::wstring_view s);
std::wstring modulePath(HMODULE module=nullptr);
}
