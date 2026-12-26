#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include "gear_management.c"

static unsigned char source[512], target[512];
static unsigned char unlock_entries[16], unlock_list[32];
static unsigned free_item, locked_item = 1;
static void *library = (void *)1;
static unsigned checks;
static void quiet_log(const char *fmt, ...) { (void)fmt; }
static const void *lookup(const void *lib, const char *name) {
    assert(lib == library);
    ++checks;
    if (!strcmp(name, "Missing")) return NULL;
    return !strcmp(name, "Locked") ? &locked_item : &free_item;
}
static bool allowed(const void *eq, const void *trooper) {
    assert(eq && trooper == target);
    return strcmp((const char *)slot_at(source, slots[0]), "WrongUnit") != 0;
}
static void put(unsigned char *trooper, int slot, const char *name, uint32_t hash) {
    unsigned char *p = trooper + inventory_offset + (size_t)slot * string_size;
    memset(p, 0, string_size);
    assert(strlen(name) < (size_t)hash_offset);
    strcpy((char *)p, name);
    memcpy(p + hash_offset, &hash, sizeof hash);
}
static void setup(void) {
    static const DK2ML_API api = {.Log=quiet_log};
    loader = &api;
    object_library = &library;
    get_equipment = lookup;
    can_use = allowed;
    inventory_offset=48; string_offset=0; hash_offset=12; string_size=16;
    unlock_cost_offset=0; list_data_offset=8; list_count_offset=16;
    paste_depth=0; checks=0; layout_active=true;
    memset(source, 0xa5, sizeof source);
    memset(target, 0x5a, sizeof target);
    memset(unlock_list, 0, sizeof unlock_list);
    for (unsigned i=0; i<sizeof slots/sizeof slots[0]; ++i) {
        slots[i]=(int)i;
        put(source, slots[i], "Allowed", 100+i);
        put(target, slots[i], "Old", 200+i);
    }
}
static void assert_inventory_matches(void) {
    for (unsigned i=0; i<sizeof slots/sizeof slots[0]; ++i)
        assert(!memcmp(slot_at(source, slots[i]), slot_at(target, slots[i]), string_size));
    for (int i=0; i<inventory_offset; ++i) assert(target[i]==0x5a);
    for (size_t i=inventory_offset+11*string_size; i<sizeof target; ++i) assert(target[i]==0x5a);
}
static void test_universal_bindings(void) {
    struct Key { const char *text; uint32_t hash; } key;
    universal_text_offset=0;
    universal_hash_offset=sizeof(char *);
    DK2ML_Regs r={0};
    r.rdx=(uintptr_t)&key;
    const char *units[]={"FOG","Rangers","FutureModUnit","UnknownClass"};
    assert(GMO_UNIVERSAL_COUNT==13);
    for(unsigned i=0;i<GMO_UNIVERSAL_COUNT;++i) universal_hashes[i]=pm_hash(universal_names[i]);
    for(unsigned i=0;i<13;++i) {
        char name[48];
        if(i<9) snprintf(name,sizeof name,"EmptyCustom%u",i+1);
        else if(i==9) strcpy(name,"EmptySupportGear");
        else if(i<12) snprintf(name,sizeof name,"EmptySupportGear%u",i-8);
        else strcpy(name,"Crowbar");
        key.hash=pm_hash(name);
        for(unsigned j=0;j<4;++j) {
            r.r8=(uintptr_t)units[j]; r.rax=0;
            key.text=name;
            assert(universal_binding_pre(&r,NULL)==DK2ML_SKIP_ORIGINAL && r.rax==1);
        }
        key.text=NULL;
        assert(universal_binding_pre(&r,NULL)==DK2ML_CALL_ORIGINAL);
        key.text="UnrelatedItem";
        assert(universal_binding_pre(&r,NULL)==DK2ML_CALL_ORIGINAL);
    }
    const char *other[]={"EmptyCustom10","EmptySupportGear1","EmptySupportGear4","EmptyArmor","Empty","RegularItem","GMO_Crowbar","e_Crowbar","RACE_Crowbar","BV_Halligan","IGCS_Crowbar_selector"};
    for(unsigned i=0;i<sizeof other/sizeof other[0];++i) {
        key.text=other[i]; key.hash=pm_hash(key.text); r.rax=0;
        assert(universal_binding_pre(&r,NULL)==DK2ML_CALL_ORIGINAL && !r.rax);
    }
}
static void sc_mock_choices(const void *trooper,const char *slot,GMO_Choices *choices) {
    assert(trooper!=target); // dependent weapon pickers read the staged copy
    assert(!strcmp(slot,"PrimaryWeaponScope") || !strcmp(slot,"PrimaryWeaponAmmo") || !strcmp(slot,"PrimaryWeaponMuzzle"));
    choices->items[choices->count++]=&free_item;
}
static void test_slot_bundle(void) {
    setup();
    trooper_size=sizeof target;sc_stars_offset=0;
    for(int i=0;i<4;++i)pm_inventory_slots[i]=slots[i];
    SC_Bundle b;
    assert(sc_capture(source,0,&b) && sc_span(b.slot)==4);
    assert(!sc_capture(source,1,&b));
    unsigned char scratch[sizeof target],before[sizeof target];
    memcpy(before,target,sizeof target);
    gmo_choices=sc_mock_choices;
    strcpy(b.names[3],"Missing");
    const char *reason = sc_rejection(target, unlock_list, &b, scratch);
    assert(reason && !strcmp(reason, "Gear definition is unavailable."));
    assert(!memcmp(before,target,sizeof target));
    strcpy(b.names[3],"Allowed");
    assert(!sc_rejection(target, unlock_list, &b, scratch));
    assert(!memcmp(before,target,sizeof target));
    sc_write(target,&b);
    assert(sc_matches(target,&b));
    assert(!memcmp(before,target,inventory_offset));
    assert(!memcmp(before+inventory_offset+4*string_size,target+inventory_offset+4*string_size,
                   sizeof target-inventory_offset-4*string_size));
    gmo_choices=NULL;
}
static void test_slot_unlock_currencies(void) {
    typedef struct { char name[PM_TEXT]; uint32_t hash, stars; } GlobalEntry;
    typedef struct { int capacity; const void *entries; int count; } UnlockList;
    const GlobalEntry global_entries[] = {{"Other", 0, 1}, {"StarOptic", 0, 1}};
    const char squad_entry[PM_TEXT] = "HonorOptic";
    const UnlockList global = {2, global_entries, 2};
    const UnlockList squad = {1, squad_entry, 1};
    const unsigned free_cost[] = {0, 0}, star_cost[] = {1, 0}, honor_cost[] = {0, 1};

    sc_global_unlocks = &global;
    sc_global_data_offset = list_data_offset = offsetof(UnlockList, entries);
    sc_global_count_offset = list_count_offset = offsetof(UnlockList, count);
    sc_global_entry_size = sizeof(GlobalEntry);
    sc_global_name_offset = string_offset = offsetof(GlobalEntry, name);
    string_size = sizeof squad_entry;
    sc_stars_offset = 0;
    unlock_cost_offset = sizeof(unsigned);

    assert(sc_unlocked(free_cost, NULL, "FreeOptic"));
    assert(sc_unlocked(star_cost, NULL, "StarOptic"));
    assert(!sc_unlocked(star_cost, &squad, "HonorOptic"));
    assert(sc_unlocked(honor_cost, &squad, "HonorOptic"));
    assert(!sc_unlocked(honor_cost, &squad, "StarOptic"));
    sc_global_unlocks = NULL;
}

static void test_locked_whole_paste(void) {
    setup();
    const int locked_slot = slots[0];
    const int stock_slot = slots[10] + 1;
    put(target, stock_slot, "Stock old", 456);
    el_inventory_count = (unsigned)stock_slot + 1;
    const size_t bytes = el_inventory_count * string_size;
    EL_PasteInventory *original = malloc(sizeof *original + bytes);
    assert(original);
    original->locked = (UINT64_C(1) << locked_slot) | (UINT64_C(1) << stock_slot);
    memcpy(original->inventory, slot_at(target, 0), bytes);
    put(target, stock_slot, "Overwrote", 123);
    DK2ML_Regs regs = {.rax=1, .scratch={
        (uintptr_t)unlock_list, (uintptr_t)source, (uintptr_t)target, (uintptr_t)original}};
    copy_post(&regs, NULL);
    assert(!strcmp((const char *)slot_at(target, locked_slot), "Old"));
    assert(!strcmp((const char *)slot_at(target, stock_slot), "Stock old"));
    uint32_t hash;
    memcpy(&hash, slot_at(target, stock_slot) + hash_offset, sizeof hash);
    assert(hash == 456);
    assert(!memcmp(slot_at(target, slots[1]), slot_at(source, slots[1]), string_size));
    assert(!regs.scratch[3] && regs.rax==1);
    el_inventory_count = 0;
}

typedef struct { int type; unsigned char allow; unsigned stars, honors; } TestHeadgear;
static const TestHeadgear beret={17,0,0,0}, helmet={17,1,0,0}, goggles={18,0,0,0}, empty_nvg={19,0,0,0};

static const void *lookup_headgear(const void *lib, const char *name) {
    assert(lib == library);
    if (!strcmp(name, "Beret")) return &beret;
    if (!strcmp(name, "Helmet")) return &helmet;
    if (!strcmp(name, "NVG")) return &goggles;
    if (!strcmp(name, "EmptyNVG")) return &empty_nvg;
    return NULL;
}
static bool nvg_model_offered = true;
static void offer_nvg(const void *trooper, const char *key, GMO_Choices *choices) {
    assert(trooper && !strcmp(key, "HelmetNVG"));
    if (nvg_model_offered) choices->items[choices->count++] = &goggles;
}
static void test_nvg_headgear(void) {
    setup();
    get_equipment = lookup_headgear;
    nvg_ready = true;
    nvg_helmet_slot = 8;
    nvg_slot = 9;
    nvg_type_offset = offsetof(TestHeadgear, type);
    nvg_allow_offset = offsetof(TestHeadgear, allow);
    nvg_helmet_type = 17;
    nvg_empty_type = 19;
    pm_inventory_slots[9] = nvg_slot;
    sc_stars_offset = offsetof(TestHeadgear, stars);
    unlock_cost_offset = offsetof(TestHeadgear, honors);
    gmo_choices = offer_nvg;
    SC_Bundle bundle = {.slot = 9, .names = {"NVG"}};

    put(target, nvg_helmet_slot, "Beret", 11);
    const char *reason = sc_rejection(target, NULL, &bundle, NULL);
    assert(reason && strstr(reason, "headgear cannot take NVGs"));
    put(target, nvg_slot, "NVG", 22);
    nvg_clear_unsupported(target, UINT64_C(1) << nvg_slot);
    assert(!strcmp((const char *)slot_at(target, nvg_slot), "NVG"));
    nvg_clear_unsupported(target, 0);
    assert(!*(const char *)slot_at(target, nvg_slot));
    uint32_t hash;
    memcpy(&hash, slot_at(target, nvg_slot) + hash_offset, sizeof hash);
    assert(hash == 0);

    put(target, nvg_slot, "EmptyNVG", 33);
    nvg_clear_unsupported(target, 0);
    assert(!strcmp((const char *)slot_at(target, nvg_slot), "EmptyNVG"));
    put(target, nvg_helmet_slot, "Helmet", 44);
    assert(!sc_rejection(target, NULL, &bundle, NULL));
    nvg_model_offered = false;
    assert(sc_rejection(target, NULL, &bundle, NULL));
    trooper_size = sizeof target;
    for (int i = 8; i < PM_EQUIPMENT; ++i) {
        pm_inventory_slots[i] = i;
        put(source, i, "", 0);
        if (i != nvg_helmet_slot) put(target, i, "", 0);
    }
    put(source, nvg_slot, "NVG", 22);
    unsigned char before[PM_EQUIPMENT * 16];
    memcpy(before, slot_at(target, 0), sizeof before);
    put(target, nvg_slot, "NVG", 22); // Stock paste applied a model the picker does not offer.
    assert(sc_whole_fallback(source, target, NULL, before, 0,NULL));
    assert(!*(const char *)slot_at(target, nvg_slot));
    nvg_model_offered = true;
    put(target, nvg_slot, "NVG", 22);
    nvg_clear_unsupported(target, 0);
    assert(!strcmp((const char *)slot_at(target, nvg_slot), "NVG"));
    gmo_choices = NULL;
    nvg_ready = false;
}

typedef struct {
    int type;
    unsigned stars, honors;
    const char *binding, *swap;
} SwapEquipment;

static const SwapEquipment swap_base = {0, 0, 0, NULL, NULL};
static const SwapEquipment swap_rifle = {0, 0, 0, "PrimaryWeaponMuzzle", "Base"};
static const SwapEquipment swap_pistol = {0, 0, 0, "SecondaryWeaponMuzzle", "Base"};
static const SwapEquipment swap_optic = {14, 0, 0, NULL, NULL};
static int swap_slot;
static bool offer_swap;

static const void *lookup_swap(const void *lib, const char *name) {
    assert(lib == library);
    if (!strcmp(name, "Base")) return &swap_base;
    if (!strcmp(name, "Suppressed")) return swap_slot ? &swap_pistol : &swap_rifle;
    if (!strcmp(name, "Optic")) return &swap_optic;
    return NULL;
}
static bool can_use_swap(const void *item, const void *trooper) {
    assert(trooper == target);
    return item == &swap_base && strcmp((const char *)slot_at(target, swap_slot), "Base");
}
static void swap_choices(const void *trooper, const char *slot, GMO_Choices *choices) {
    const char *weapon = (const char *)slot_at(trooper, pm_inventory_slots[swap_slot]);
    if (!strcmp(slot, pm_slot_keys[swap_slot + 3])) {
        assert(!strcmp(weapon, "Base"));
        if (offer_swap) choices->items[choices->count++] = swap_slot ? &swap_pistol : &swap_rifle;
    } else {
        assert(!strcmp(slot, pm_slot_keys[swap_slot + 1]));
        assert(!strcmp(weapon, "Suppressed"));
        choices->items[choices->count++] = &swap_optic;
    }
}
static void test_suppressed_swaps(void) {
    setup();
    trooper_size = sizeof target;
    get_equipment = lookup_swap;
    can_use = can_use_swap;
    gmo_choices = swap_choices;
    gmo_type_offset = offsetof(SwapEquipment, type);
    sc_stars_offset = offsetof(SwapEquipment, stars);
    unlock_cost_offset = offsetof(SwapEquipment, honors);
    sc_binding_offset = offsetof(SwapEquipment, binding);
    sc_swap_offset = offsetof(SwapEquipment, swap);
    sc_firearm_type = 0;
    sc_muzzle_swap_ready = true;
    for (int i = 0; i < 8; ++i) pm_inventory_slots[i] = i;

    unsigned char scratch[sizeof target], before[sizeof target];
    for (swap_slot = 0; swap_slot <= 4; swap_slot += 4) {
        SC_Bundle bundle = {.slot = swap_slot, .names = {"Suppressed", "Optic"}};
        for (int equipped_base = 0; equipped_base < 2; ++equipped_base) {
            put(target, swap_slot, equipped_base ? "Base" : "Other", 17);
            memcpy(before, target, sizeof target);
            offer_swap = true;
            assert(!sc_rejection(target, NULL, &bundle, scratch));
            offer_swap = false;
            assert(sc_rejection(target, NULL, &bundle, scratch));
            assert(!memcmp(before, target, sizeof target));
        }
    }
    sc_muzzle_swap_ready = false;
    gmo_choices = NULL;
}

typedef struct { int type; unsigned cost; const char *name, *label, *description; } NameGear;
static const NameGear name_original = {1, 0, "Original", "Role armor", "Original description"};
static const NameGear name_match = {1, 0, "Match", "Role armor", "Different description"};
static const NameGear name_second = {1, 0, "Second", "Role armor", NULL};
static const NameGear name_green_source = {1, 0, "Original", "@armor_green", "@desc_green_source"};
static const NameGear name_green = {1, 0, "Match", "@armor_green", "@desc_green_target"};
static const NameGear name_multicam = {1, 0, "A_Multicam", "@armor_mc", "@desc_mc"};
static const NameGear name_other_green = {1, 0, "OtherGreen", "@armor_mc", "@desc_green_target"};
static bool name_offer_exact, name_offer_duplicate, name_use_colors, name_description_tie;
static const char *localize_test_armor(const char *key, bool silent, bool use_default) {
    (void)silent;
    (void)use_default;
    if (!strncmp(key, "@desc_green_", 12)) return "Color: Ranger Green.";
    if (!strcmp(key, "@desc_mc")) return "Color: Multicam.";
    assert(!strcmp(key, "@armor_green") || !strcmp(key, "@armor_mc"));
    return "Role armor";
}

static const void *lookup_name(const void *lib, const char *name) {
    assert(lib == library);
    if (!strcmp(name, "Original")) return name_use_colors ? &name_green_source : &name_original;
    return NULL;
}
static void offer_names(const void *trooper, const char *slot, GMO_Choices *choices) {
    assert(trooper == target && !strcmp(slot, "Armor"));
    if (name_description_tie) choices->items[choices->count++] = &name_other_green;
    if (name_offer_duplicate) choices->items[choices->count++] = name_use_colors ? &name_multicam : &name_second;
    choices->items[choices->count++] = name_use_colors ? &name_green : &name_match;
    if (name_offer_exact) choices->items[choices->count++] = &name_original;
}
static void test_same_name_fallback(void) {
    setup();
    get_equipment = lookup_name;
    gmo_choices = offer_names;
    gmo_type_offset = offsetof(NameGear, type);
    sc_stars_offset = unlock_cost_offset = offsetof(NameGear, cost);
    sc_item_name = offsetof(NameGear, name);
    sc_item_tooltip = offsetof(NameGear, label);
    sc_item_description = offsetof(NameGear, description);
    sc_empty_type = 19;
    pm_inventory_slots[10] = 10;
    sc_fallback_ready = true;
    const SC_Bundle wanted = {.slot = 10, .names = {"Original"}};
    SC_Bundle resolved = wanted;
    name_offer_exact = true;
    assert(!sc_rejection(target, NULL, &resolved, NULL));
    assert(!memcmp(resolved.names, wanted.names, sizeof wanted.names));
    name_offer_exact = false;
    assert(!sc_rejection(target, NULL, &resolved, NULL));
    assert(!strcmp(resolved.names[0], "Match"));
    assert(resolved.names[0][6] == 0);
    name_offer_duplicate = true;
    resolved = wanted;
    assert(!sc_rejection(target, NULL, &resolved, NULL));
    assert(!strcmp(resolved.names[0], "Second"));
    resolved = wanted;
    name_use_colors = true;
    sc_localize = localize_test_armor;
    assert(!sc_rejection(target, NULL, &resolved, NULL));
    assert(!strcmp(resolved.names[0], "Match"));
    resolved = wanted;
    name_description_tie = true;
    assert(!sc_rejection(target, NULL, &resolved, NULL));
    assert(!strcmp(resolved.names[0], "OtherGreen"));
    name_description_tie = false;
    name_use_colors = false;
    assert(!strcmp((const char *)slot_at(target, 10), "Old"));

    for (int i = 8; i < PM_EQUIPMENT; ++i) {
        pm_inventory_slots[i] = i;
        put(source, i, "", 0);
        put(target, i, "", 0);
    }
    put(source, 10, "Original", 11);
    put(target, 10, "Old", 12);
    unsigned char before[PM_EQUIPMENT * 16];
    memcpy(before, slot_at(target, 0), sizeof before);
    name_offer_duplicate = false;
    sc_whole_fallback(source, target, NULL, before, UINT64_C(1) << 10,NULL);
    assert(!strcmp((const char *)slot_at(target, 10), "Old"));
    sc_whole_fallback(source, target, NULL, before, 0,NULL);
    assert(!strcmp((const char *)slot_at(target, 10), "Match"));
    assert(strstr(sc_status, "1 slot"));
    sc_fallback_ready = false;
    gmo_choices = NULL;
}

static unsigned char rac_squad[64+4*512];
static int32_t rac_counts[4],rac_secondary[4],rac_smokes[4];
static bool rac_scopes[4],rac_fail_begin;
static unsigned rac_saves,rac_refreshes,rac_begins,rac_ends;
static unsigned char *rac_target(int i){return rac_squad+64+(size_t)i*512;}
static int rac_index(const void *tr){
    for(int i=0;i<4;i++)if(tr==rac_target(i))return i;
    return -1;
}
static const void *rac_mock_squad(const void *tr){return rac_index(tr)>=0?rac_squad:NULL;}
static bool rac_mock_get(const void *tr,int32_t slot,int32_t *count){
    if(slot!=0&&slot!=11)return false;
    int i=rac_index(tr);
    if(tr==source){*count=slot==0?3:4;return true;}
    if(i<0)return false;
    *count=slot==0?rac_counts[i]:rac_smokes[i];return true;
}
static bool rac_mock_secondary(const void *tr,int32_t slot,int32_t *count){
    if(slot!=0)return false;
    int i=rac_index(tr);
    if(tr==source){*count=0;return true;}
    if(i<0)return false;
    *count=rac_secondary[i];return true;
}
static bool rac_mock_set(void *tr,int32_t slot,const char *item,int32_t count){
    int i=rac_index(tr);assert(i>=0&&rac_scopes[i]&&(slot==0||slot==11));
    assert(!strcmp(item,slot==0?"Allowed":"Flash")&&!strcmp((const char*)slot_at(tr,slot),item));
    if(slot==0)rac_counts[i]=count;else rac_smokes[i]=count;return true;
}
static bool rac_mock_set_secondary(void *tr,int32_t slot,const char *item,int32_t count){
    int i=rac_index(tr);assert(i>=0&&rac_scopes[i]&&slot==0);
    assert(!strcmp(item,"Allowed")&&!strcmp((const char*)slot_at(tr,slot),item));
    rac_secondary[i]=count;return true;
}
static bool rac_mock_begin(void *tr){
    int i=rac_index(tr);assert(i>=0&&!rac_scopes[i]);
    if(rac_fail_begin)return false;
    rac_scopes[i]=true;rac_begins++;return true;
}
static void rac_mock_end(void *tr){
    int i=rac_index(tr);assert(i>=0&&rac_scopes[i]);
    rac_scopes[i]=false;rac_ends++;
}
static const GMO_RacApi rac_mock_api={
    sizeof(GMO_RacApi),rac_mock_get,rac_mock_set,rac_mock_begin,rac_mock_end,
    rac_mock_secondary,rac_mock_set_secondary
};
static const GMO_RacApi *rac_lookup_table;
static uint32_t rac_lookup_version;
static const void *rac_mock_lookup_interface(const char *name,uint32_t minimum,uint32_t *version){
    assert(!strcmp(name,"RAC.LoadoutCounts")&&minimum==1);
    *version=rac_lookup_version;return rac_lookup_table;
}
static void rac_mock_save(void){
    if(gmo_rac&&!rac_fail_begin){
        assert(rac_scopes[0]&&rac_scopes[1]&&!rac_scopes[2]&&!rac_scopes[3]);
    }
    rac_saves++;
}
static void rac_mock_refresh(void *tr,void *inventory){(void)tr;(void)inventory;rac_refreshes++;}
static void rac_mock_stats(void *tr,const void *squad,bool b,void *screen){
    (void)tr;(void)squad;(void)b;(void)screen;
}
static void *rac_mock_find(void *under,const char *name){(void)under;(void)name;return NULL;}
static bool rac_mock_allowed(const void *equipment,const void *tr){
    assert(equipment);return tr!=rac_target(3);
}
static void rac_mock_choices(const void *tr,const char *slot,GMO_Choices *choices){
    (void)tr;(void)slot;choices->items[choices->count++]=&free_item;
}
static void test_rac_slot_integration(void){
    setup();
    static const DK2ML_API fake={.Log=quiet_log,.GuiFind=rac_mock_find,.GetInterface=rac_mock_lookup_interface};
    loader=&fake;trooper_size=512;sc_stars_offset=unlock_cost_offset=0;
    can_use=rac_mock_allowed;gmo_choices=rac_mock_choices;sc_fallback_ready=false;sc_muzzle_swap_ready=false;
    for(int i=0;i<PM_EQUIPMENT;i++)pm_inventory_slots[i]=i;
    put(source,0,"Allowed",100);
    for(int i=1;i<4;i++)put(source,i,"",0);
    memset(rac_squad,0,sizeof rac_squad);
    int roster_count=4;memcpy(rac_squad,&roster_count,4);strcpy((char*)rac_squad+8,"Unit");
    pm_squad_count=0;pm_squad_roster=64;el_squad_name=8;el_trooper_name=0;
    el_inventory_count=PM_EQUIPMENT;el_group_names[0]="PrimaryWeapon";
    pm_get_squad=rac_mock_squad;pm_live_roster=rac_target(0);pm_live_squad=rac_squad;
    pm_context.count=4;pm_live_selected=sc_owner=rac_target(0);sc_unlocks_offset=32;
    static void *screen=(void*)1, *gui=&screen;
    pm_game_gui=&gui;pm_gui_screen=0;pm_roster_save=rac_mock_save;
    pm_update_inventory=rac_mock_refresh;pm_update_stats=rac_mock_stats;
    for(int i=0;i<4;i++){
        snprintf((char*)rac_target(i),48,"Trooper%d",i);
        put(rac_target(i),0,i==1||i==2?"Allowed":"Old",20+i);
        for(int j=1;j<4;j++)put(rac_target(i),j,"",0);
        rac_counts[i]=i+5;rac_secondary[i]=i+1;rac_smokes[i]=2;
        rac_scopes[i]=false;
    }
    rac_saves=rac_refreshes=rac_begins=rac_ends=0;rac_fail_begin=false;
    gmo_rac=&rac_mock_api;
    SC_Bundle b;
    assert(sc_capture_copy(source,0,&b)&&b.rac.have_count&&b.rac.count==3&&
           b.rac.have_secondary&&b.rac.secondary==0);
    sc_apply(&b,true,"[Unit|Trooper2]\nlocked=PrimaryWeapon\n");
    assert(!strcmp((const char*)slot_at(rac_target(0),0),"Allowed"));
    assert(rac_counts[0]==3&&rac_counts[1]==3&&rac_secondary[0]==0&&rac_secondary[1]==0);
    assert(rac_counts[2]==7&&rac_counts[3]==8&&rac_secondary[2]==3&&rac_secondary[3]==4);
    assert(!strcmp((const char*)slot_at(rac_target(3),0),"Old"));
    assert(rac_saves==1&&rac_refreshes==1&&rac_begins==2&&rac_ends==2);
    for(int i=0;i<4;i++)assert(!rac_scopes[i]&&rac_smokes[i]==2);
    assert(strstr(sc_status,"Applied to 2 troopers")&&strstr(sc_status,"1 locked, 1 unavailable"));

    // Identical gear with a different count is a count-only action.
    sc_owner=rac_target(1);rac_counts[1]=9;
    sc_apply(&b,false,NULL);
    assert(rac_counts[1]==3&&rac_saves==1&&rac_refreshes==2&&rac_ends==3);
    sc_apply(&b,false,NULL);
    assert(rac_begins==3&&rac_ends==3&&rac_refreshes==2);

    // Denied scopes do not block gear or silently set counts.
    rac_fail_begin=true;sc_owner=rac_target(0);put(rac_target(0),0,"Old",20);rac_counts[0]=6;
    sc_apply(&b,false,NULL);
    assert(!strcmp((const char*)slot_at(rac_target(0),0),"Allowed")&&rac_counts[0]==6);
    assert(strstr(sc_status,"RAC counts could not be applied"));

    // If RAC is not installed, retain ordinary GMO behavior.
    gmo_rac=NULL;rac_fail_begin=false;put(rac_target(0),0,"Old",20);
    assert(sc_capture_copy(source,0,&b)&&!b.rac.have_count&&!b.rac.have_secondary);
    sc_apply(&b,false,NULL);
    assert(!strcmp((const char*)slot_at(rac_target(0),0),"Allowed")&&rac_counts[0]==6);
    assert(rac_begins==3&&rac_ends==3);
    // Native whole-loadout Paste All: begin scopes for every recipient
    // including the native hook's possible rejected recipients. Counts are
    // transferred only by the actual per-trooper copy callback.
    gmo_rac=&rac_mock_api;
    for(int i=0;i<PM_EQUIPMENT;i++)put(source,i,"",0);
    put(source,0,"Allowed",100);put(source,11,"Flash",101);
    for(unsigned i=0;i<sizeof slots/sizeof slots[0];i++)slots[i]=(int)i+14;
    for(int i=0;i<4;i++){
        for(int j=0;j<PM_EQUIPMENT;j++)put(rac_target(i),j,"",0);
        put(rac_target(i),0,i==1||i==2?"Allowed":"Old",20+i);
        put(rac_target(i),11,i==1?"Flash":"Smoke",40+i);
        rac_counts[i]=i+5;rac_secondary[i]=i+1;rac_smokes[i]=2;
    }
    pm_class_offset=448;
    for(int i=0;i<4;i++)strcpy((char*)rac_target(i)+pm_class_offset,"Role");
    void *gui_fields[2]={rac_target(0),source};
    pm_gui_selected=0;rac_whole_copied_offset=sizeof(void*);
    DK2ML_Regs outer={.rcx=(uintptr_t)gui_fields,.rdx=1};
    assert(paste_pre(&outer,NULL)==DK2ML_CALL_ORIGINAL);
    assert(rac_whole_active&&paste_depth==1);
    for(int i=0;i<4;i++)assert(rac_scopes[i]);
    for(int i=0;i<4;i++){
        DK2ML_Regs inner={.rcx=(uintptr_t)unlock_list,.rdx=(uintptr_t)source,.r8=(uintptr_t)rac_target(i),.rax=1};
        assert(copy_pre(&inner,NULL)==DK2ML_CALL_ORIGINAL);
        if(i==2){
            // Simulate era's locked primary and utility slots. The native
            // helper may write them, GMO restores before RAC applies.
            free((void*)(uintptr_t)inner.scratch[3]);
            size_t bytes=el_inventory_count*string_size;
            EL_PasteInventory *original=malloc(sizeof *original+bytes);
            assert(original);
            original->locked=(UINT64_C(1)<<0)|(UINT64_C(1)<<11);
            memcpy(original->inventory,slot_at(rac_target(i),0),bytes);
            inner.scratch[3]=(uintptr_t)original;
        }
        if(i<3){
            put(rac_target(i),0,"Allowed",100);put(rac_target(i),11,"Flash",101);
        }else inner.rax=0;
        copy_post(&inner,NULL);
    }
    assert(rac_counts[0]==3&&rac_counts[1]==3&&rac_secondary[0]==0&&rac_secondary[1]==0);
    assert(rac_smokes[0]==4&&rac_smokes[1]==4);
    assert(rac_counts[2]==7&&rac_counts[3]==8&&rac_secondary[2]==3&&rac_secondary[3]==4);
    assert(rac_smokes[2]==2&&rac_smokes[3]==2);
    assert(!strcmp((const char*)slot_at(rac_target(2),11),"Smoke"));
    assert(!strcmp((const char*)slot_at(rac_target(3),0),"Old"));
    for(int i=0;i<4;i++)assert(rac_scopes[i]); // still scoped during native Save and outer post
    paste_post(&outer,NULL);
    assert(!rac_whole_active&&!paste_depth&&rac_begins==rac_ends);
    for(int i=0;i<4;i++)assert(!rac_scopes[i]);

    // The native bulk path may inline copying and bypass the inner hook
    // completely. Only exact-class targets, accepted items, and unlocked
    // counts receive updates in the outer post-hook.
    strcpy((char*)rac_target(3)+pm_class_offset,"OtherRole");
    el_group_names[11]="UtilityPouch1";
    for(int i=0;i<4;i++){
        put(rac_target(i),0,"Allowed",100);
        put(rac_target(i),11,"Flash",101);
        rac_counts[i]=i+5;rac_secondary[i]=i+1;rac_smokes[i]=2;
    }
    // A native rejected utility slot remains different.
    put(rac_target(1),11,"Smoke",22);
    outer=(DK2ML_Regs){.rcx=(uintptr_t)gui_fields,.rdx=1};
    paste_pre(&outer,NULL);assert(rac_whole_active&&rac_whole_active->section_count==3);
    rac_whole_collect_section(rac_whole_active,rac_target(0),rac_target(0),4,
        "[Unit|Trooper2]\nlocked=PrimaryWeapon UtilityPouch1\n");
    for(int i=0;i<4;i++)assert(rac_scopes[i]); // native Save occurs here
    // No calls to copy_pre or copy_post in this fixture.
    paste_post(&outer,NULL);
    assert(rac_counts[0]==3&&rac_counts[1]==3&&rac_secondary[0]==0&&rac_secondary[1]==0);
    assert(rac_smokes[0]==4&&rac_smokes[1]==2);
    assert(rac_counts[2]==7&&rac_counts[3]==8&&rac_secondary[2]==3&&rac_secondary[3]==4);
    assert(rac_smokes[2]==2&&rac_smokes[3]==2);
    assert(rac_begins==rac_ends);
    for(int i=0;i<4;i++)assert(!rac_scopes[i]);

    // Single whole-loadout paste does not scope or change other troopers.
    rac_counts[0]=6;
    outer=(DK2ML_Regs){.rcx=(uintptr_t)gui_fields,.rdx=0};
    paste_pre(&outer,NULL);
    assert(rac_scopes[0]&&!rac_scopes[1]&&!rac_scopes[2]&&!rac_scopes[3]);
    DK2ML_Regs inner={.rcx=(uintptr_t)unlock_list,.rdx=(uintptr_t)source,.r8=(uintptr_t)rac_target(0),.rax=1};
    copy_pre(&inner,NULL);copy_post(&inner,NULL);paste_post(&outer,NULL);
    assert(rac_counts[0]==3&&rac_counts[2]==7&&rac_begins==rac_ends);
    gmo_rac=NULL;rac_whole_copied_offset=-1;
    outer=(DK2ML_Regs){.rcx=(uintptr_t)gui_fields,.rdx=1};
    paste_pre(&outer,NULL);assert(!rac_whole_active);paste_post(&outer,NULL);
    rac_lookup_table=NULL;rac_lookup_version=0;gmo_rac_discover(NULL,NULL);
    assert(!gmo_rac); // older RAC or absent RAC: no API, no new calls
    GMO_RacApi prefix=rac_mock_api;
    prefix.structSize=(uint32_t)offsetof(GMO_RacApi,GetSecondaryCount);
    rac_lookup_table=&prefix;rac_lookup_version=1;gmo_rac_discover(NULL,NULL);
    assert(gmo_rac==&prefix&&!gmo_rac_has_secondary());
    prefix.structSize=4;gmo_rac_discover(NULL,NULL);assert(!gmo_rac);
    rac_lookup_table=&rac_mock_api;gmo_rac_discover(NULL,NULL);
    assert(gmo_rac==&rac_mock_api&&gmo_rac_has_secondary());
    rac_lookup_table=NULL;gmo_rac_discover(NULL,NULL);assert(!gmo_rac);
    puts("RAC whole-loadout checks passed: native scopes, locked and rejected slots, identical gear, and optional absence.");
    pm_get_squad=NULL;gmo_choices=NULL;
    el_inventory_count=0;sc_owner=NULL;
    puts("RAC slot integration checks passed: zero, identical gear, locked/incompatible recipients, managed save, and optional absence.");
}
int main(void) {
    test_rac_slot_integration();
    test_locked_whole_paste();
    test_slot_bundle();
    test_universal_bindings();
    setup();
    assert(supplement_loadout(unlock_list, source, target, 0)==0);
    assert_inventory_matches(); // both extras, final cosmetic, hashes; identity/stats preserved
    assert(checks==11);
    assert(supplement_loadout(unlock_list, source, target, 0)==0 && checks==11);
    put(source, slots[0], "", 0); put(source, slots[1], "", 0);
    assert(supplement_loadout(unlock_list, source, target, 0)==0);
    assert_inventory_matches(); // explicitly empty slots clear previously equipped items

    setup(); put(source, slots[0], "WrongUnit", 101);
    assert(supplement_loadout(unlock_list, source, target, 0)==11);
    assert(!strcmp((const char *)slot_at(target, slots[0]), "Old"));
    setup(); put(source, slots[1], "Missing", 102);
    assert(supplement_loadout(unlock_list, source, target, 0)==1);
    assert(!strcmp((const char *)slot_at(target, slots[1]), "Old"));

    setup(); put(source, slots[1], "Locked", 12345);
    assert(supplement_loadout(unlock_list, source, target, 0)==1);
    assert(!strcmp((const char *)slot_at(target, slots[1]), "Old"));
    memset(unlock_entries, 0, sizeof unlock_entries);
    uint32_t hash=12345; memcpy(unlock_entries+hash_offset, &hash, sizeof hash);
    const void *entries=unlock_entries; int count=1;
    memcpy(unlock_list+list_data_offset, &entries, sizeof entries);
    memcpy(unlock_list+list_count_offset, &count, sizeof count);
    assert(supplement_loadout(unlock_list, source, target, 0)==0);
    assert_inventory_matches();

    setup();
    DK2ML_Regs regs={.rcx=(uintptr_t)unlock_list, .rdx=(uintptr_t)source, .r8=(uintptr_t)target, .rax=1};
    copy_pre(&regs, NULL); copy_post(&regs, NULL);
    assert(checks==0); // unrelated helper calls have no side effects
    DK2ML_Regs paste_regs=regs; // Each hook receives its own per-callback scratch storage.
    paste_pre(&paste_regs, NULL); copy_pre(&regs, NULL);
    regs.rcx=regs.rdx=regs.r8=0; // original may clobber every volatile argument
    copy_post(&regs, NULL); paste_post(&paste_regs, NULL);
    assert_inventory_matches(); assert(paste_depth==0 && regs.rax==1);
    regs.rax=0; copy_post(&regs, NULL); assert(regs.rax==0);
    put(source, slots[1], "Missing", 999); regs.rax=1;
    copy_post(&regs, NULL); assert(regs.rax==0);
    setup(); layout_active=false;
    regs=(DK2ML_Regs){.rcx=(uintptr_t)unlock_list, .rdx=(uintptr_t)source, .r8=(uintptr_t)target};
    paste_pre(&regs,NULL);
    DK2ML_Regs copy_regs=regs;
    copy_pre(&copy_regs,NULL); copy_post(&copy_regs,NULL);
    paste_post(&regs,NULL);
    assert(checks==0 && paste_depth==0);
    puts("Extended paste checks passed: full/empty extra slots, all cosmetics, hashes, compatibility, unlocks, hook scope, saved arguments, partial failures, and unchanged non-equipment memory.");
    test_slot_unlock_currencies();
    test_nvg_headgear();
    test_suppressed_swaps();
    test_same_name_fallback();
    puts("Suppressed variant checks passed: primary and secondary muzzle swaps, unavailable variants, and staged optics.");
    puts("NVG compatibility checks passed: berets, compatible helmets, empty slots, and era locks.");
    puts("Slot unlock checks passed: global stars, squad honors, free gear, and locked gear.");
    return 0;
}
