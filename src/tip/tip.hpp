#pragma once
#include "bridge.hpp"
#include <msctf.h>
#include <inputscope.h>
#include <wrl/client.h>
#include <atomic>
namespace lingua::tip {
using Microsoft::WRL::ComPtr;
inline constexpr CLSID id={0x9c025f11,0xd1a2,0x4adb,{0x98,0xb6,0x54,0x84,0x8c,0x9d,0xc3,0x17}};
inline constexpr GUID profile={0xdbfb444b,0x2839,0x41c7,{0x92,0xb2,0xde,0xa0,0x1d,0x5c,0x09,0xad}};
inline constexpr LANGID langs[]={0x0409,0x0419,0x0415,0x0422};
extern HMODULE module;extern std::atomic<long> objects;
HRESULT create(REFIID iid,void** pp);
bool allowedScopes(const InputScope* scopes,UINT count);
bool plainNative(HWND w);
bool permitted(ITfThreadMgr* tm,ITfContext* ctx,ITfRange* r,TfEditCookie ec,bool write);
}
