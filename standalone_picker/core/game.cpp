// Derived from era's MIT-licensed game bindings, equipment picker subset.
#include "core/game.h"
#include <cstring>
#include <initializer_list>
namespace game {
const DK2ML_API* api = nullptr;
dk2ml::Enum EVENT_CLICK{"GUI::Item::eItemEventType", "EVENT_CLICK"};
dk2ml::Enum EVENT_CURSOR_DOWN{"GUI::Item::eItemEventType", "EVENT_CURSOR_DOWN"};
dk2ml::Enum EVENT_CURSOR_HOVER{"GUI::Item::eItemEventType", "EVENT_CURSOR_HOVER"};
dk2ml::Enum EVENT_CURSOR_HOVER_END{"GUI::Item::eItemEventType", "EVENT_CURSOR_HOVER_END"};
dk2ml::Enum EVENT_DRAG{"GUI::Item::eItemEventType", "EVENT_DRAG"};
dk2ml::Enum EVENT_SCROLL_DOWN{"GUI::Item::eItemEventType", "EVENT_SCROLL_DOWN"};
dk2ml::Enum EVENT_SCROLL_UP{"GUI::Item::eItemEventType", "EVENT_SCROLL_UP"};
dk2ml::Field<const char*> EqpFirearm_Template_suppressedImg{"EqpFirearm_Template", "suppressedImg", dk2ml::Optional};
dk2ml::Field<const char*> EqpFirearm_Template_suppressedSwitch{"EqpFirearm_Template", "suppressedSwitch",
                                                               dk2ml::Optional};
dk2ml::Field<const char*> EqpFirearm_Template_szCaliberInfo{"EqpFirearm_Template", "szCaliberInfo", dk2ml::Optional};
dk2ml::Enum EquipmentType_EMPTY{"EquipmentType::eType", "EMPTY"};
dk2ml::Enum EquipmentType_FIREARM{"EquipmentType::eType", "FIREARM"};
dk2ml::Field<uint8_t> Equipment_Template_category{"Equipment_Template", "category"};
dk2ml::Field<const char*> Equipment_Template_guiImage{"Equipment_Template", "guiImage"};
dk2ml::Field<const char*> Equipment_Template_inventoryBinding{"Equipment_Template", "inventoryBinding"};
dk2ml::Field<int> Equipment_Template_type{"Equipment_Template", "type"};
dk2ml::Field<void*> GUIManager_m_pRoot{"GUIManager", "m_pRoot"};
dk2ml::Fn<void*(const void*)> GUI_Button_CloneInternal{"GUI::Button::CloneInternal"};
dk2ml::Fn<void(void*, void*, void*)> GUI_Button_UpdatePointerReferences{"GUI::Button::UpdatePointerReferences"};
dk2ml::Global<uint8_t> GUI_Button_vftable{"??_7Button@GUI@@6B@"};
dk2ml::Fn<void(void*)> GUI_ItemList_Init{"?Init@ItemList@GUI@@QEAAXXZ"};
dk2ml::Fn<void*(const void*)> GUI_Item_CloneInternal{"?CloneInternal@Item@GUI@@UEBAPEAV12@XZ"};
dk2ml::Fn<void(void*)> GUI_Item_Hide{"GUI::Item::Hide"};
dk2ml::Fn<void(void*, const char*)> GUI_Item_SetName{"GUI::Item::SetName"};
dk2ml::Fn<void(void*)> GUI_Item_Show{"GUI::Item::Show"};
dk2ml::Fn<void(void*, void*, void*)> GUI_Item_UpdatePointerReferences{
    "?UpdatePointerReferences@Item@GUI@@UEAAXPEAV12@0@Z"};
dk2ml::Field<int> GUI_Item_m_alignFlags{"GUI::Item", "m_alignFlags"};
dk2ml::Field<float> GUI_Item_m_alignOffset{"GUI::Item", "m_alignOffset"};
dk2ml::Field<bool> GUI_Item_m_bStealFocus{"GUI::Item", "m_bStealFocus"};
dk2ml::Field<float> GUI_Item_m_localOrigin{"GUI::Item", "m_localOrigin"};
dk2ml::Field<int> GUI_Item_m_size{"GUI::Item", "m_size"};
dk2ml::Fn<void*(const void*)> GUI_StaticImage_CloneInternal{"GUI::StaticImage::CloneInternal", dk2ml::Optional};
dk2ml::Fn<void(void*, const char*)> GUI_StaticImage_SetImageAndImplicitSize{
    "GUI::StaticImage::SetImageAndImplicitSize"};
dk2ml::Field<uint8_t> GUI_StaticImage_m_renderObject{"GUI::StaticImage", "m_renderObject"};
dk2ml::Global<uint8_t> GUI_StaticImage_vftable{"??_7StaticImage@GUI@@6B@"};
dk2ml::Fn<bool(void*, const char*)> GUI_StaticText_ChangeText{"?ChangeText@StaticText@GUI@@QEAA_NPEBD@Z"};
dk2ml::Field<char*> GUI_StaticText_m_text{"GUI::StaticText", "m_text"};
dk2ml::Field<uint8_t> GUI_StaticText_m_textRenderObject{"GUI::StaticText", "m_textRenderObject"};
dk2ml::Global<uint8_t> GUI_StaticText_vftable{"??_7StaticText@GUI@@6B@"};
dk2ml::Field<uint32_t> GUI_sTextRenderObject_color{"GUI::sTextRenderObject", "color"};
dk2ml::Field<void*> GameGUI_m_pCustomizationScreen{"GameGUI", "m_pCustomizationScreen"};
dk2ml::Field<const char*> HashedString_m_pString{"HashedString", "m_pString"};
dk2ml::Field<int> List_sValue_m_elements{"List<ModifiableParamsList::sValue>", "m_elements", dk2ml::Optional};
dk2ml::Field<void*> List_sValue_m_list{"List<ModifiableParamsList::sValue>", "m_list", dk2ml::Optional};
dk2ml::Fn<const char*(const char*, bool, bool)> Loca_GetTextForId{"?GetTextForId@Loca@@YAPEBDPEBD_N1@Z"};
dk2ml::Field<uint8_t> ModifiableParamsList_params{"ModifiableParamsList", "params", dk2ml::Optional};
dk2ml::Fn<const void*(const void*, const char*)> ObjectLibrary_GetEquipment{
    "?GetEquipment@ObjectLibrary@@QEBAPEBVEquipment_Template@@PEBD@Z"};
dk2ml::Field<bool> RenderObject2D_bNeedsUpdate{"RenderObject2D", "bNeedsUpdate"};
dk2ml::Field<float> RenderObject2D_scale{"RenderObject2D", "scale"};
dk2ml::Field<float> RenderObject2D_size{"RenderObject2D", "size"};
dk2ml::Field<char> StaticString32_m_szString{"StaticString<32>", "m_szString"};
dk2ml::Global<void*> g_pGUIManager{"g_pGUIManager"};
dk2ml::Global<void*> g_pGameGUI{"g_pGameGUI"};
dk2ml::Global<void*> g_pObjectLibrary{"?g_pObjectLibrary@@3PEAVObjectLibrary@@EA"};
dk2ml::Field<uint8_t> sValue_name{"ModifiableParamsList::sValue", "name", dk2ml::Optional};
dk2ml::Field<float> sValue_val{"ModifiableParamsList::sValue", "val", dk2ml::Optional};
dk2ml::TypeSize sizeof_sValue{"ModifiableParamsList::sValue", dk2ml::Optional};
namespace {
bool g_suppressedSwitchUsable = true, g_suppressedImgUsable = true, g_caliberInfoUsable = true, g_paramsUsable = false;
constexpr int32_t kFirearmFieldsStart = 264;
bool AllResolved(std::initializer_list<const dk2ml::Binding*> needed, const char* off)
{
    for (const dk2ml::Binding* b : needed)
        if (!b->Resolved()) {
            if (off)
                api->Log("%s: a name it needs is missing (listed above)", off);
            return false;
        }
    return true;
}
bool CheckParams()
{
    if (!AllResolved({&ModifiableParamsList_params, &List_sValue_m_list, &List_sValue_m_elements, &sizeof_sValue,
                      &sValue_name, &sValue_val},
                     "misfiled-rifle regrouping off"))
        return false;
    int32_t params = ModifiableParamsList_params.Offset(), list = List_sValue_m_list.Offset(),
            val = sValue_val.Offset();
    uint32_t size = sizeof_sValue.Get();
    if (params % 8 != 0 || params >= 32 || list % 8 != 0 || List_sValue_m_elements.Offset() < 0 ||
        sValue_name.Offset() != 0 || val < 32 || static_cast<uint32_t>(val) + 4 > size) {
        api->Log(
            "misfiled-rifle regrouping off: ModifiableParamsList layout looks wrong (params=%d list=%d,%d sValue size=%u val=%d)",
            params, list, List_sValue_m_elements.Offset(), size, val);
        return false;
    }
    return true;
}
void CheckFirearmFields()
{
    int32_t suppressed = EqpFirearm_Template_suppressedSwitch.Offset();
    if (suppressed % 8 != 0 || suppressed < kFirearmFieldsStart) { // -1 (missing) too: ResolveAll logged it
        if (suppressed >= 0)
            api->Log("EqpFirearm_Template::suppressedSwitch offset %d looks wrong, not used", suppressed);
        g_suppressedSwitchUsable = false;
    }
    // suppressedImg (1.14) comes right after suppressedSwitch (+384 in build 114)
    int32_t suppressedImg = EqpFirearm_Template_suppressedImg.Offset();
    if (suppressedImg % 8 != 0 || suppressedImg < kFirearmFieldsStart) { // -1 (missing, as before 1.14) too
        if (suppressedImg >= 0)
            api->Log("EqpFirearm_Template::suppressedImg offset %d looks wrong, not used", suppressedImg);
        g_suppressedImgUsable = false;
    }
    // szCaliberInfo comes before suppressedSwitch; without a usable suppressedSwitch to check it against, it isn't
    // trusted either
    int32_t caliber = EqpFirearm_Template_szCaliberInfo.Offset();
    if (caliber % 8 != 0 || caliber < kFirearmFieldsStart || !g_suppressedSwitchUsable || caliber >= suppressed) {
        if (caliber >= 0)
            api->Log("EqpFirearm_Template::szCaliberInfo offset %d looks wrong, not used", caliber);
        g_caliberInfoUsable = false;
    }
}
}
int32_t SuppressedImgOffset()
{
    return g_suppressedImgUsable ? EqpFirearm_Template_suppressedImg.Offset() : -1;
}
int32_t CaliberInfoOffset()
{
    return g_caliberInfoUsable ? EqpFirearm_Template_szCaliberInfo.Offset() : -1;
}
constexpr int kMaxParams = 256;
float ModifiableParam(const void* tmpl, const char* name, float fallback)
{
    if (!g_paramsUsable || !tmpl)
        return fallback;
    const uint8_t* list = static_cast<const uint8_t*>(tmpl) + ModifiableParamsList_params.Offset();
    const uint8_t* values = dk2ml::At<const uint8_t*>(list, List_sValue_m_list.Offset());
    int count = dk2ml::At<int>(list, List_sValue_m_elements.Offset());
    if (!values || count <= 0 || count > kMaxParams)
        return fallback;
    uint32_t stride = sizeof_sValue.Get();
    for (int i = 0; i < count; i++) {
        const uint8_t* v = values + static_cast<size_t>(i) * stride;
        const char* key = reinterpret_cast<const char*>(v + sValue_name.Offset() + StaticString32_m_szString.Offset());
        if (std::strncmp(key, name, 32) == 0)
            return dk2ml::At<float>(v, sValue_val.Offset());
    }
    return fallback;
}
bool Resolve()
{
    if (!dk2ml::ResolveAll(api)) return false;
    int32_t image = Equipment_Template_guiImage.Offset(), category = Equipment_Template_category.Offset(), binding = Equipment_Template_inventoryBinding.Offset();
    if (image % 8 != 0 || category % 8 != 0 || binding % 8 != 0) {
        api->Log("GMO picker: incompatible equipment template layout");
        return false;
    }
    CheckFirearmFields();
    g_paramsUsable = CheckParams();
    return true;
}
} // namespace game
