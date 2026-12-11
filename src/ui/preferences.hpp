#pragma once
#include "glass.hpp"
#include "language.hpp"
namespace lingua::ui {
class Preferences {
    struct Impl;std::unique_ptr<Impl> p;
public:
    using Save=std::function<std::wstring(const Settings&,const Dictionary&,bool)>;
    Preferences(Save,std::function<void(const Settings&,RECT)>);~Preferences();
    void show(const Settings&,const Dictionary&);HWND hwnd()const;
};
}
