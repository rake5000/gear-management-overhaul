// Derived from era's MIT-licensed game bindings, only the equipment picker subset.
#pragma once
#include <cstdint>
#include "dk2ml.hpp"
namespace game {
extern const DK2ML_API* api;
extern dk2ml::Enum EVENT_CLICK;
extern dk2ml::Enum EVENT_CURSOR_DOWN;
extern dk2ml::Enum EVENT_CURSOR_HOVER;
extern dk2ml::Enum EVENT_CURSOR_HOVER_END;
extern dk2ml::Enum EVENT_DRAG;
extern dk2ml::Enum EVENT_SCROLL_DOWN;
extern dk2ml::Enum EVENT_SCROLL_UP;
extern dk2ml::Field<const char*> EqpFirearm_Template_suppressedImg;
extern dk2ml::Field<const char*> EqpFirearm_Template_suppressedSwitch;
extern dk2ml::Field<const char*> EqpFirearm_Template_szCaliberInfo;
extern dk2ml::Enum EquipmentType_EMPTY;
extern dk2ml::Enum EquipmentType_FIREARM;
extern dk2ml::Field<uint8_t> Equipment_Template_category;
extern dk2ml::Field<const char*> Equipment_Template_guiImage;
extern dk2ml::Field<const char*> Equipment_Template_inventoryBinding;
extern dk2ml::Field<int> Equipment_Template_type;
extern dk2ml::Field<void*> GUIManager_m_pRoot;
extern dk2ml::Fn<void*(const void* item)> GUI_Button_CloneInternal;
extern dk2ml::Fn<void(void* item, void* localRoot, void* globalRoot)> GUI_Button_UpdatePointerReferences;
extern dk2ml::Global<uint8_t> GUI_Button_vftable;
extern dk2ml::Fn<void(void* itemList)> GUI_ItemList_Init;
extern dk2ml::Fn<void*(const void* item)> GUI_Item_CloneInternal;
extern dk2ml::Fn<void(void* item)> GUI_Item_Hide;
extern dk2ml::Fn<void(void* item, const char* name)> GUI_Item_SetName;
extern dk2ml::Fn<void(void* item)> GUI_Item_Show;
extern dk2ml::Fn<void(void* item, void* localRoot, void* globalRoot)> GUI_Item_UpdatePointerReferences;
extern dk2ml::Field<int> GUI_Item_m_alignFlags;
extern dk2ml::Field<float> GUI_Item_m_alignOffset;
extern dk2ml::Field<bool> GUI_Item_m_bStealFocus;
extern dk2ml::Field<float> GUI_Item_m_localOrigin;
extern dk2ml::Field<int> GUI_Item_m_size;
extern dk2ml::Fn<void*(const void* item)> GUI_StaticImage_CloneInternal;
extern dk2ml::Fn<void(void* staticImage, const char* texture)> GUI_StaticImage_SetImageAndImplicitSize;
extern dk2ml::Field<uint8_t> GUI_StaticImage_m_renderObject;
extern dk2ml::Global<uint8_t> GUI_StaticImage_vftable;
extern dk2ml::Fn<bool(void* staticText, const char* text)> GUI_StaticText_ChangeText;
extern dk2ml::Field<char*> GUI_StaticText_m_text;
extern dk2ml::Field<uint8_t> GUI_StaticText_m_textRenderObject;
extern dk2ml::Global<uint8_t> GUI_StaticText_vftable;
extern dk2ml::Field<uint32_t> GUI_sTextRenderObject_color;
extern dk2ml::Field<void*> GameGUI_m_pCustomizationScreen;
extern dk2ml::Field<const char*> HashedString_m_pString;
extern dk2ml::Field<int> List_sValue_m_elements;
extern dk2ml::Field<void*> List_sValue_m_list;
extern dk2ml::Fn<const char*(const char* id, bool a, bool b)> Loca_GetTextForId;
extern dk2ml::Field<uint8_t> ModifiableParamsList_params;
extern dk2ml::Fn<const void*(const void* objectLibrary, const char* name)> ObjectLibrary_GetEquipment;
extern dk2ml::Field<bool> RenderObject2D_bNeedsUpdate;
extern dk2ml::Field<float> RenderObject2D_scale;
extern dk2ml::Field<float> RenderObject2D_size;
extern dk2ml::Field<char> StaticString32_m_szString;
extern dk2ml::Global<void*> g_pGUIManager;
extern dk2ml::Global<void*> g_pGameGUI;
extern dk2ml::Global<void*> g_pObjectLibrary;
extern dk2ml::Field<uint8_t> sValue_name;
extern dk2ml::Field<float> sValue_val;
extern dk2ml::TypeSize sizeof_sValue;
bool Resolve();
int32_t SuppressedImgOffset();
int32_t CaliberInfoOffset();
float ModifiableParam(const void* tmpl, const char* name, float fallback);
inline void* GameGUI()
{
    return *g_pGameGUI;
}
inline void* ObjectLibrary()
{
    return *g_pObjectLibrary;
}
inline void* GuiRoot()
{
    void* manager = *g_pGUIManager;
    return manager ? GUIManager_m_pRoot(manager) : nullptr;
}
inline void* CustomizationScreen()
{
    void* gameGUI = GameGUI();
    return gameGUI ? GameGUI_m_pCustomizationScreen(gameGUI) : nullptr;
}
}
