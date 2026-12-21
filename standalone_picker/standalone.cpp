// GMO integration of the upstream equipment grid. UIe keeps ownership if loaded.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "core/game.h"
#include "equipment/grid.h"

namespace {
bool ready = false;
int ListPre(DK2ML_Regs* r, void*)
{
    r->scratch[0] = reinterpret_cast<uint64_t>(dk2ml::Arg<void*>(r, 0));
    return DK2ML_CALL_ORIGINAL;
}
void ListPost(DK2ML_Regs* r, void*)
{
    void* screen = game::CustomizationScreen();
    if (!screen || !game::api->GuiFind(screen, "#r5k_gmo_v01_layout")) return;
    Grid_OnListInit(reinterpret_cast<void*>(r->scratch[0]));
}
void GuiLoaded(const DK2ML_Event*, void*)
{
    if (ready) Grid_OnGuiLoaded();
}
void PluginsLoaded(const DK2ML_Event*, void*)
{
    // All enabled native plugins are loaded now, regardless of mod order.
    if (GetModuleHandleW(L"dk2_eras_ui_enhancements.dll")) {
        game::api->Log("GMO equipment grid: UI Enhancements detected; using its picker.");
        return;
    }
    if (!game::Resolve() || !dk2ml::Hook(game::api, game::GUI_ItemList_Init, ListPre, ListPost)) {
        game::api->Log("GMO equipment grid unavailable; keeping the stock list.");
        return;
    }
    ready = true;
    game::api->Log("GMO standalone equipment grid enabled (three named columns).");
}
}
extern "C" int gmo_init_standalone_picker(const DK2ML_API* api)
{
    game::api = api;
    return api->Subscribe(DK2ML_EVENT_GUI_LOADED, GuiLoaded, nullptr) == DK2ML_OK &&
           api->Subscribe(DK2ML_EVENT_PLUGINS_LOADED, PluginsLoaded, nullptr) == DK2ML_OK;
}
