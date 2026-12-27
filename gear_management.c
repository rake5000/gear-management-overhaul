#include "third_party/dk2ml/dk2ml.h"
#include <stdbool.h>

DK2ML_PLUGIN_MANIFEST(3, "Gear Management Overhaul", "0.5.53-dev", "Rake5000", "", 116);
static const DK2ML_API *loader;
#include "rac_slot_counts.h"
#ifdef GMO_STANDALONE_PICKER
int gmo_init_standalone_picker(const DK2ML_API *api);
#endif
/* Initialization-only diagnostics. Never substitute unverified addresses or layouts. */
static void *gmo_require_symbol(const char *name) {
    void *p=loader->ResolveSymbol(name);
    if(!p)loader->Log("GMO compatibility: missing symbol %s",name);
    return p;
}
static int32_t gmo_require_field(const char *type,const char *field) {
    int32_t offset=loader->GetFieldOffset(type,field);
    if(offset<0)loader->Log("GMO compatibility: missing field %s::%s",type,field);
    return offset;
}
static uint32_t gmo_require_size(const char *type) {
    uint32_t size=loader->GetTypeSize(type);
    if(!size)loader->Log("GMO compatibility: missing type size %s",type);
    return size;
}
static DK2ML_Status gmo_require_enum(const char *type,const char *name,int64_t *value) {
    DK2ML_Status result=loader->GetEnumValue(type,name,value);
    if(result!=DK2ML_OK)loader->Log("GMO compatibility: missing enum %s::%s (status %d)",type,name,(int)result);
    return result;
}
static void **object_library;
static const void *(*get_equipment)(const void *, const char *);
static bool (*can_use)(const void *, const void *);
static int inventory_offset, string_offset, hash_offset, unlock_cost_offset;
static int list_data_offset, list_count_offset;
static unsigned string_size, trooper_size;
static unsigned paste_depth;
static bool layout_active;
static const char *slot_names[] = {"SUPPORT_GEAR2", "SUPPORT_GEAR3", "CUSTOM1", "CUSTOM2", "CUSTOM3", "CUSTOM4",
                                  "CUSTOM5", "CUSTOM6", "CUSTOM7", "CUSTOM8", "CUSTOM9"};
static int slots[sizeof slot_names / sizeof slot_names[0]];

static const unsigned char *slot_at(const void *trooper, int slot) {
    return (const unsigned char *)trooper + inventory_offset + (size_t)slot * string_size;
}

#include "era_slot_locks.h"

static bool paste_diagnostics;
static const char *(*paste_slot_name)(int);
static int paste_class_offset;
static void diag_slot(const char *action, const void *target, int slot,
                      const char *before, const char *incoming, const char *outcome) {
    if (!paste_diagnostics) return;
    const char *name = el_ready ? (const char *)target + el_trooper_name : "?";
    const char *class_name = (const char *)target + paste_class_offset;
    const char *key = paste_slot_name ? paste_slot_name(slot) : NULL;
    const char *after = (const char *)slot_at(target, slot) + string_offset;
    loader->Log("GMO paste [%s] recipient='%.47s' class='%.47s' slot=%s(%d) before='%.47s' incoming='%.47s' after='%.47s' outcome=%s",
                action, name, class_name, key ? key : "?", slot, before, incoming, after, outcome);
}

static void reset_paste_diagnostics(const DK2ML_Option *option, void *user) {
    (void)option;
    (void)user;
    paste_diagnostics = false;
}

static bool nvg_ready;
static int nvg_helmet_slot, nvg_slot, nvg_type_offset, nvg_allow_offset;
static int nvg_helmet_type, nvg_empty_type;

static int nvg_equipment_type(const void *equipment) {
    int type;
    memcpy(&type, (const unsigned char *)equipment + nvg_type_offset, sizeof type);
    return type;
}

static bool nvg_helmet_allows(const void *trooper) {
    if (!nvg_ready) return true;
    const char *name = (const char *)slot_at(trooper, nvg_helmet_slot) + string_offset;
    const void *helmet = *name && object_library && *object_library
        ? get_equipment(*object_library, name) : NULL;
    return helmet && nvg_equipment_type(helmet) == nvg_helmet_type &&
           *((const unsigned char *)helmet + nvg_allow_offset) != 0;
}

static bool nvg_is_equipped(const char *name) {
    if (!*name) return false;
    const void *item = object_library && *object_library ? get_equipment(*object_library, name) : NULL;
    return !item || nvg_equipment_type(item) != nvg_empty_type;
}

static void nvg_clear_unsupported(void *trooper, uint64_t locked) {
    if (!nvg_ready || el_is_locked(locked, nvg_slot)) return;
    unsigned char *entry = (unsigned char *)trooper + inventory_offset + (size_t)nvg_slot * string_size;
    if (nvg_is_equipped((const char *)entry + string_offset) && !nvg_helmet_allows(trooper))
        memset(entry, 0, string_size);
}

static bool init_nvg_compatibility(int64_t inventory_count) {
    int64_t helmet, nvg, helmet_type, empty_type;
    nvg_type_offset = gmo_require_field("Equipment_Template", "type");
    nvg_allow_offset = gmo_require_field("EqpArmor_Template", "allowNVG");
    if (nvg_type_offset < 0 || nvg_allow_offset < 0 ||
        (unsigned)nvg_type_offset + sizeof(int) > gmo_require_size("Equipment_Template") ||
        (unsigned)nvg_allow_offset >= gmo_require_size("EqpArmor_Template") ||
        gmo_require_enum("Inventory::eType", "HELMET", &helmet) != DK2ML_OK ||
        gmo_require_enum("Inventory::eType", "HELMET_NVG", &nvg) != DK2ML_OK ||
        gmo_require_enum("EquipmentType::eType", "HELMET", &helmet_type) != DK2ML_OK ||
        gmo_require_enum("EquipmentType::eType", "EMPTY", &empty_type) != DK2ML_OK ||
        helmet < 0 || helmet >= inventory_count || nvg < 0 || nvg >= inventory_count) return false;
    nvg_helmet_slot = (int)helmet;
    nvg_slot = (int)nvg;
    nvg_helmet_type = (int)helmet_type;
    nvg_empty_type = (int)empty_type;
    nvg_ready = true;
    return true;
}

static bool unlocked(const void *equipment, const void *unlocks, const unsigned char *item) {
    unsigned cost;
    memcpy(&cost, (const unsigned char *)equipment + unlock_cost_offset, sizeof cost);
    if (!cost) return true;
    if (!unlocks) return false;
    int count;
    const unsigned char *entries;
    memcpy(&count, (const unsigned char *)unlocks + list_count_offset, sizeof count);
    memcpy(&entries, (const unsigned char *)unlocks + list_data_offset, sizeof entries);
    if (count < 0 || count > 100000 || (count && !entries)) return false;
    for (int i = 0; i < count; ++i) {
        if (!memcmp(entries + (size_t)i * string_size + hash_offset, item + hash_offset, sizeof(uint32_t))) return true;
    }
    return false;
}

/* StaticString<48> owns no allocation: copy both the text and its cached hash.
 * Called inside the game's paste operation, before its Save and inventory refresh. */
static unsigned supplement_loadout(const void *unlocks, const void *source, void *target, uint64_t locked) {
    if (!source || !target || source == target) return 0;
    unsigned rejected = 0;
    for (unsigned i = 0; i < sizeof slots / sizeof slots[0]; ++i) {
        if (el_is_locked(locked, slots[i])) continue;
        const unsigned char *from = slot_at(source, slots[i]);
        unsigned char *to = (unsigned char *)target + inventory_offset + (size_t)slots[i] * string_size;
        if (!memcmp(from, to, string_size)) continue;
        const char *name = (const char *)from + string_offset;
        if (*name) {
            const void *equipment = *object_library ? get_equipment(*object_library, name) : NULL;
            if (!equipment || !can_use(equipment, target) || !unlocked(equipment, unlocks, from)) {
                loader->Log("Paste retained %s: item '%s' is missing, unavailable, or incompatible with the target.", slot_names[i], name);
                ++rejected;
                continue;
            }
        }
        memcpy(to, from, string_size);
    }
    return rejected;
}

typedef struct GMO_RacWholePaste GMO_RacWholePaste;
static GMO_RacWholePaste *gmo_rac_whole_begin(void *gui,bool all);
static void gmo_rac_whole_prepare(const void *source,void *target);
static void gmo_rac_whole_apply(const void *source,void *target,uint64_t locked,uint64_t fallback);
static void gmo_rac_whole_end(GMO_RacWholePaste *scope);
static int paste_pre(DK2ML_Regs *regs, void *user) {
    (void)user;
    regs->scratch[0] = layout_active ? 1 : 0;
    regs->scratch[1]=0;
    if (regs->scratch[0]) {
        ++paste_depth;
        regs->scratch[1]=(uintptr_t)gmo_rac_whole_begin((void*)(uintptr_t)DK2ML_Arg(regs,0),
            (DK2ML_Arg(regs,1)&0xffu)!=0);
    }
    return DK2ML_CALL_ORIGINAL;
}

static void paste_post(DK2ML_Regs *regs, void *user) {
    (void)user;
    if (regs->scratch[0] && paste_depth) {
        gmo_rac_whole_end((GMO_RacWholePaste*)(uintptr_t)regs->scratch[1]);
        --paste_depth;
    }
}

static bool sc_fallback_ready;
static bool sc_whole_fallback(const void *source, void *target, const void *unlocks,
                              const unsigned char *before, uint64_t locked,uint64_t *rac_fallback);

typedef struct {
    uint64_t locked;
    unsigned char inventory[];
} EL_PasteInventory;

static int copy_pre(DK2ML_Regs *regs, void *user) {
    (void)user;
    regs->scratch[0] = paste_depth ? DK2ML_Arg(regs, 0) : 0;
    regs->scratch[1] = paste_depth ? DK2ML_Arg(regs, 1) : 0;
    regs->scratch[2] = paste_depth ? DK2ML_Arg(regs, 2) : 0;
    regs->scratch[3] = 0;
    if (!regs->scratch[1] || !regs->scratch[2]) return DK2ML_CALL_ORIGINAL;
    gmo_rac_whole_prepare((const void*)(uintptr_t)regs->scratch[1],(void*)(uintptr_t)regs->scratch[2]);

    char *lock_file = el_read_locks();
    const void *target = (const void *)(uintptr_t)regs->scratch[2];
    const uint64_t locked = el_trooper_locks(lock_file, target);
    free(lock_file);
    if (!locked && !paste_diagnostics && !sc_fallback_ready) {
        const void *source = (const void *)(uintptr_t)regs->scratch[1];
        if (!nvg_ready || !el_inventory_count ||
            !memcmp(slot_at(source, nvg_slot), slot_at(target, nvg_slot), string_size))
            return DK2ML_CALL_ORIGINAL;
    }

    const size_t bytes = (size_t)el_inventory_count * string_size;
    EL_PasteInventory *original = malloc(sizeof *original + bytes);
    if (!original) {
        if (!locked) return DK2ML_CALL_ORIGINAL;
        regs->scratch[1] = 0;
        regs->rax = 0;
        return DK2ML_SKIP_ORIGINAL;
    }
    original->locked = locked;
    memcpy(original->inventory, slot_at(target, 0), bytes);
    regs->scratch[3] = (uintptr_t)original;
    return DK2ML_CALL_ORIGINAL;
}

static void copy_post(DK2ML_Regs *regs, void *user) {
    (void)user;
    if (!regs->scratch[1] || !regs->scratch[2]) return;
    void *target = (void *)(uintptr_t)regs->scratch[2];
    EL_PasteInventory *original = (EL_PasteInventory *)(uintptr_t)regs->scratch[3];
    const uint64_t locked = original ? original->locked : 0;
    if (original) {
        // This helper returns before the game saves or refreshes the pasted loadout.
        for (unsigned slot = 0; slot < el_inventory_count; ++slot) {
            if (el_is_locked(locked, (int)slot))
                memcpy((unsigned char *)target + inventory_offset + (size_t)slot * string_size,
                       original->inventory + (size_t)slot * string_size, string_size);
        }
    }
    unsigned rejected = supplement_loadout((const void *)(uintptr_t)regs->scratch[0],
                                          (const void *)(uintptr_t)regs->scratch[1], target, locked);
    uint64_t rac_fallback=0;
    if (original && sc_whole_fallback((const void *)(uintptr_t)regs->scratch[1], target,
                                     (const void *)(uintptr_t)regs->scratch[0], original->inventory, locked,&rac_fallback))
        ++rejected;
    nvg_clear_unsupported(target, locked);
    gmo_rac_whole_apply((const void*)(uintptr_t)regs->scratch[1],target,locked,rac_fallback);
    if (original && paste_diagnostics) {
        const void *source = (const void *)(uintptr_t)regs->scratch[1];
        for (unsigned slot = 1; slot < el_inventory_count; ++slot) {
            const char *before = (const char *)original->inventory + (size_t)slot * string_size + string_offset;
            const char *incoming = (const char *)slot_at(source, (int)slot) + string_offset;
            const char *after = (const char *)slot_at(target, (int)slot) + string_offset;
            const char *outcome = !strncmp(before, after, 48)
                ? (!strncmp(before, incoming, 48) ? "already matched" :
                   el_is_locked(locked, (int)slot) ? "locked" : "unchanged by paste")
                : "changed";
            diag_slot("whole loadout", target, (int)slot, before, incoming, outcome);
        }
    }
    free(original);
    regs->scratch[3] = 0;
    // Preserve an existing partial-failure result; let the game's normal warning run.
    if (rejected) regs->rax &= ~UINT64_C(0xff);
    if (paste_diagnostics) loader->Log("Extended paste completed: both extra support slots and all nine cosmetics checked; %u additional rejected slot(s).", rejected);
}

static bool init_copying(void) {
    void *copy = gmo_require_symbol("CopyTrooperLoadoutTo");
    void *paste = gmo_require_symbol("GameGUI::Customize_OnPasteLoadout");
    object_library = gmo_require_symbol("g_pObjectLibrary");
    get_equipment = (const void *(*)(const void *, const char *))gmo_require_symbol("?GetEquipment@ObjectLibrary@@QEBAPEBVEquipment_Template@@PEBD@Z");
    can_use = (bool (*)(const void *, const void *))gmo_require_symbol("CanEquipmentBeUsedBy");
    inventory_offset = gmo_require_field("Roster::Trooper", "inventory");
    string_offset = gmo_require_field("StaticString<48>", "m_szString");
    hash_offset = gmo_require_field("StaticString<48>", "m_hash");
    unlock_cost_offset = gmo_require_field("Equipment_Template", "unlockCostBH");
    list_data_offset = gmo_require_field("List<StaticString<48> >", "m_list");
    list_count_offset = gmo_require_field("List<StaticString<48> >", "m_elements");
    string_size = gmo_require_size("StaticString<48>");
    trooper_size = gmo_require_size("Roster::Trooper");
    int64_t count;
    if (!copy || !paste || !object_library || !get_equipment || !can_use || inventory_offset < 0 ||
        string_offset < 0 || hash_offset < 0 || unlock_cost_offset < 0 || list_data_offset < 0 || list_count_offset < 0 ||
        !string_size || !trooper_size || (unsigned)hash_offset + sizeof(uint32_t) > string_size ||
        gmo_require_enum("Inventory::eType", "NUM_VALUES", &count) != DK2ML_OK || count <= 0 ||
        (uint64_t)inventory_offset + (uint64_t)count * string_size > trooper_size) return false;
    if (!init_nvg_compatibility(count)) return false;
    el_inventory_count = count <= 64 ? (unsigned)count : 0;
    for (unsigned i = 0; i < sizeof slots / sizeof slots[0]; ++i) {
        int64_t slot;
        if (gmo_require_enum("Inventory::eType", slot_names[i], &slot) != DK2ML_OK || slot < 0 || slot >= count) return false;
        slots[i] = (int)slot;
    }
    if (loader->CreateSafeHook(paste, paste_pre, paste_post, NULL) != DK2ML_OK ||
        loader->CreateSafeHook(copy, copy_pre, copy_post, NULL) != DK2ML_OK ||
        loader->EnableHook(paste) != DK2ML_OK || loader->EnableHook(copy) != DK2ML_OK) return false;
    return true;
}

#include "presets_runtime.h"
#include "portrait_picker.h"
#include "universal_bindings.h"
#include "slot_visibility.h"
#include "developer_item_names.h"
#include "slot_actions.h"
#include "rac_whole_paste.h"

static uint64_t el_trooper_locks(const char *text, const void *trooper) {
    if (!text || !trooper) return 0;
    const void *squad = pm_get_squad(trooper);
    if (!squad) return 0;

    char name[PM_TEXT], squad_name[32];
    if (!pm_read_static(trooper, el_trooper_name, name, sizeof name) || !*name ||
        !pm_read_static(squad, el_squad_name, squad_name, sizeof squad_name)) return 0;

    char key[sizeof name + sizeof squad_name + 12];
    int length = snprintf(key, sizeof key, "%s|%s", squad_name, name);
    int count, index = -1;
    bool namesake = false;
    memcpy(&count, (const unsigned char *)squad + pm_squad_count, sizeof count);
    if (count > 0 && count <= PM_MEMBERS) {
        const unsigned char *roster = (const unsigned char *)squad + pm_squad_roster;
        for (int i = 0; i < count; ++i) {
            const void *other = roster + (size_t)i * trooper_size;
            char other_name[PM_TEXT];
            if (other == trooper) index = i;
            else if (pm_read_static(other, el_trooper_name, other_name, sizeof other_name) &&
                     !strcmp(name, other_name)) namesake = true;
        }
    }
    if (namesake && index >= 0)
        snprintf(key + length, sizeof key - (size_t)length, "#%d", index + 1);
    return el_section_locks(text, key);
}

static void el_init(void) {
    if (!el_inventory_count) return;
    const char *(*slot_name)(int) = (const char *(*)(int))loader->ResolveSymbol("Inventory::GetNameForEnum");
    const int name = loader->GetFieldOffset("sHumanId", "name");
    const int squad_string = loader->GetFieldOffset("StaticString<32>", "m_szString");
    if (!slot_name || name < 0 || squad_string < 0 ||
        (uint64_t)pg_id_offset + name + string_offset + PM_TEXT > trooper_size) return;
    el_trooper_name = pg_id_offset + name + string_offset;
    el_squad_name = pm_squad_name + squad_string;
    for (unsigned slot = 1; slot < el_inventory_count; ++slot)
        el_group_names[slot] = slot_name((int)slot);
    // era locks attachments with their main weapon, and NVGs with the helmet.
    for (int group = 0; group <= 4; group += 4)
        for (int attachment = 1; attachment <= 3; ++attachment)
            el_group_names[pm_inventory_slots[group + attachment]] = el_group_names[pm_inventory_slots[group]];
    el_group_names[pm_inventory_slots[9]] = el_group_names[pm_inventory_slots[8]];
    el_ready = true;
}

static void check_layout(const DK2ML_Event *event, void *user) {
    (void)event;
    (void)user;
    layout_active = false;
    sc_notice_until = 0;
    sc_pending = SC_COPY;
    pm_layout_loaded();
    pg_layout_loaded();
    void *screen = loader->GuiFind(NULL, "Customization_Screen");
    if (!screen || !loader->GuiFind(screen, "#r5k_gmo_v01_layout")) {
        loader->Log("Gear Management Overhaul layout is inactive; extended paste is idle.");
        return;
    }
    const char *slots[] = {"Helmet", "Armor", "Custom1", "Custom2", "Custom3", "Custom4", "Custom5", "Custom6",
                           "Custom7", "Custom8", "Custom9", "SupportGear1", "SupportGear2", "SupportGear3"};
    void *inventory = loader->GuiFind(screen, "#inventory_panel");
    for (unsigned i = 0; i < sizeof slots / sizeof slots[0]; ++i) {
        if (!loader->GuiFind(inventory, slots[i])) {
            loader->Log("Combined layout is missing slot %s.", slots[i]);
            return;
        }
    }
    layout_active = true;
    sc_bind(screen);
    pm_layout_loaded();
    pg_layout_loaded();
}

DK2ML_EXPORT int DK2ML_PluginInit(const DK2ML_API *api, const DK2ML_PluginInfo *info) {
    (void)info;
    if (!api || api->apiVersion<3 || api->GetGameVersion()!=116) return 1;
    loader = api;
    api->Log("GMO compatibility: initializing for DK2 %u",api->GetGameVersion());
    if (!init_copying()) {
        api->Log("Extended paste initialization failed; no guessing of game layouts or addresses.");
        return 1;
    }
    if (!init_presets()) {
        api->Log("Preset manager initialization failed.");
        return 2;
    }
    if (!init_portraits()) {
        api->Log("Portrait picker initialization failed.");
        return 3;
    }
    if (!init_universal_bindings()) {
        api->Log("Universal equipment binding initialization failed.");
        return 4;
    }
    if (!init_slot_visibility()) api->Log("Automatic slot visibility unavailable. Keeping the original inventory layout.");
    el_init();
    paste_slot_name = (const char *(*)(int))loader->ResolveSymbol("Inventory::GetNameForEnum");
    paste_class_offset = pm_class_offset + string_offset;
    const DK2ML_Option diagnostics = {
        .structSize = sizeof diagnostics, .type = DK2ML_OPTION_BOOL,
        .label = "Paste diagnostics", .tooltip = "Log slot-by-slot paste results for this session.",
        .value = &paste_diagnostics
    };
    const DK2ML_Option reset_diagnostics = {
        .structSize = sizeof reset_diagnostics, .type = DK2ML_OPTION_BUTTON,
        .label = "Reset to defaults", .onChange = reset_paste_diagnostics
    };
    if (loader->AddOption) {
        loader->AddOption(&diagnostics);
        loader->AddOption(&reset_diagnostics);
    }
    sc_init();
    if(api->GuiChildren && api->GuiIsShown && api->GuiShow &&
       api->Subscribe(DK2ML_EVENT_FRAME,gmo_dev_names_frame,NULL)!=DK2ML_OK)
        api->Log("GMO: developer item names unavailable.");
    rac_whole_copied_offset=loader->GetFieldOffset("GameGUI","m_pCustomizeCopiedTrooper");
    if(api->Subscribe(DK2ML_EVENT_PLUGINS_LOADED,gmo_rac_discover,NULL)!=DK2ML_OK)
        api->Log("GMO: optional RAC interface discovery unavailable.");
    if (api->Subscribe(DK2ML_EVENT_GUI_LOADED, check_layout, NULL) != DK2ML_OK) return 1;
#ifdef GMO_STANDALONE_PICKER
    if (!gmo_init_standalone_picker(api)) api->Log("GMO standalone equipment grid initialization unavailable.");
#endif
    api->Log("Gear Management Overhaul v0.5.53-dev loaded.");
    return 0;
}
