#pragma once
#include "base.hpp"
#include <functional>
#include <memory>
namespace lingua::ui {
bool dark(const Settings&);bool highContrast();bool motion();void backdrop(HWND,const Settings&);
struct PanelModel {std::wstring title,body;std::vector<std::wstring> choices;bool apply=false;};
class Panel {
    struct Impl;std::unique_ptr<Impl> p;
public:
    explicit Panel(std::function<void(int)> action);~Panel();
    void show(PanelModel m,const Settings& s,RECT anchor);
    void hide();bool visible()const;bool composed()const;HWND hwnd()const;
};
}
