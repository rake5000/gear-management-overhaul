/* DK2 1.15 picker output. Validate the full layout before passing caller-owned
 * storage to the game. A saturated or unexpected list must never hide gear. */
typedef struct {
    int capacity;
    const void **items;
    int count;
    bool borrowed;
} GMO_Choices;

static void (*gmo_choices)(const void *,const char *,GMO_Choices *);
static int gmo_type_offset;
static bool gmo_crowbar_picker_ready;

static int gmo_item_type(const void *item) {
    int type;
    memcpy(&type,(const unsigned char *)item+gmo_type_offset,sizeof type);
    return type;
}

/* The stock crowbar can be used but isn't always enumerated by the picker.
 * Reuse the game's item pointer and existing list storage, without replacing
 * the list or assuming which units are installed. */
static void gmo_offer_crowbar(GMO_Choices *choices) {
    if(!choices || !choices->items || choices->count<0 || choices->capacity<=0 ||
       choices->count>choices->capacity || !object_library || !*object_library)return;
    const void *crowbar=get_equipment(*object_library,"Crowbar");
    if(!crowbar)return;
    for(int i=0;i<choices->count;++i)if(choices->items[i]==crowbar)return;
    if(choices->count<choices->capacity)choices->items[choices->count++]=crowbar;
}
static int gmo_choices_pre(DK2ML_Regs *regs,void *user) {
    (void)user;
    const char *slot=(const char *)(uintptr_t)DK2ML_Arg(regs,1);
    regs->scratch[0]=layout_active && slot && !strcmp(slot,"SupportGear3")?DK2ML_Arg(regs,2):0;
    return DK2ML_CALL_ORIGINAL;
}
static void gmo_choices_post(DK2ML_Regs *regs,void *user) {
    (void)user;
    gmo_offer_crowbar((GMO_Choices *)(uintptr_t)regs->scratch[0]);
}

static bool gmo_slot_visible(const void *trooper,int index,int empty_type) {
    char name[PM_TEXT];
    if (!pm_read_static(slot_at(trooper,pm_inventory_slots[index]),string_offset,name,sizeof name))
        return true;
    if (*name) {
        const void *current=get_equipment(*object_library,name);
        // Keep even unavailable or unresolved roster entries accessible.
        if (!current || gmo_item_type(current)!=empty_type) return true;
    }
    enum { CAPACITY=256 };
    const void *buffer[CAPACITY];
    GMO_Choices choices={CAPACITY,buffer,0,true};
    gmo_choices(trooper,pm_slot_keys[index],&choices);
    if (choices.items!=buffer || choices.count<0 || choices.count>=CAPACITY) return true;
    // Keep visibility and the picker consistent even if nested hooks are suppressed.
    if(gmo_crowbar_picker_ready && !strcmp(pm_slot_keys[index],"SupportGear3"))gmo_offer_crowbar(&choices);
    for (int i=0;i<choices.count;++i)
        if (!buffer[i] || gmo_item_type(buffer[i])!=empty_type) return true;
    return false;
}

static int gmo_inventory_pre(DK2ML_Regs *regs,void *user) {
    (void)user;
    regs->scratch[0]=DK2ML_Arg(regs,0);
    regs->scratch[1]=DK2ML_Arg(regs,1);
    return DK2ML_CALL_ORIGINAL;
}

static void gmo_update_slot_visibility(const void *trooper,void *panel) {
    if (!trooper || !panel || !*object_library) return;
    const void *empty=get_equipment(*object_library,"EmptyUtility");
    int empty_type=empty ? gmo_item_type(empty) : -1;
    for (int i=0;i<PM_EQUIPMENT;++i) {
        const char *key=pm_slot_keys[i];
        // DK2 owns dependent controls, including implicit defaults that
        // need not appear in the roster. Some picker paths require a parent.
        if (strstr(key,"Scope") || strstr(key,"Ammo") || strstr(key,"Muzzle") ||
            !strcmp(key,"HelmetNVG")) continue;
        void *slot=loader->GuiFind(panel,key);
        if (!slot) continue;
        bool show=!empty || gmo_slot_visible(trooper,i,empty_type);
        if (!!loader->GuiIsShown(slot)!=show) loader->GuiShow(slot,show);
    }
}

static void gmo_inventory_post(DK2ML_Regs *regs,void *user) {
    (void)user;
    void *panel=(void *)(uintptr_t)regs->scratch[1];
    if (!layout_active || !panel) return;
    void *screen=loader->GuiFind(NULL,"Customization_Screen");
    if (screen && loader->GuiFind(screen,"#inventory_panel")==panel)
        gmo_update_slot_visibility((const void *)(uintptr_t)regs->scratch[0],panel);
}

static int gmo_equip_pre(DK2ML_Regs *regs,void *user) {
    (void)user;
    regs->scratch[0]=DK2ML_Arg(regs,2);
    return DK2ML_CALL_ORIGINAL;
}

static void gmo_equip_post(DK2ML_Regs *regs,void *user) {
    (void)user;
    const void *trooper=(const void *)(uintptr_t)regs->scratch[0];
    void *screen=pm_gear_screen();
    if (screen && trooper && pm_pointer(*pm_game_gui,pm_gui_selected)==trooper)
        gmo_update_slot_visibility(trooper,loader->GuiFind(screen,"#inventory_panel"));
}

static bool init_slot_visibility(void) {
    const char *list="List<Equipment_Template const *>";
    gmo_type_offset=gmo_require_field("Equipment_Template","type");
    if (gmo_type_offset<0 || (size_t)gmo_type_offset+sizeof(int)>gmo_require_size("Equipment_Template") ||
        gmo_require_size(list)!=sizeof(GMO_Choices) ||
        gmo_require_field(list,"m_size")!=(int)offsetof(GMO_Choices,capacity) ||
        gmo_require_field(list,"m_list")!=(int)offsetof(GMO_Choices,items) ||
        gmo_require_field(list,"m_elements")!=(int)offsetof(GMO_Choices,count) ||
        gmo_require_field(list,"m_bUserMemory")!=(int)offsetof(GMO_Choices,borrowed)) return false;
    gmo_choices=(void (*)(const void *,const char *,GMO_Choices *))gmo_require_symbol("Customize_GetEquipmentListItems");
    if(!gmo_choices)return false;
    void *picker=(void *)gmo_choices;
    gmo_crowbar_picker_ready=loader->CreateSafeHook(picker,gmo_choices_pre,gmo_choices_post,NULL)==DK2ML_OK &&
                             loader->EnableHook(picker)==DK2ML_OK;
    if(!gmo_crowbar_picker_ready)loader->Log("GMO compatibility: stock crowbar picker extension unavailable.");
    void *refresh=(void *)pm_update_inventory;
    if (loader->CreateSafeHook(refresh,gmo_inventory_pre,gmo_inventory_post,NULL)!=DK2ML_OK ||
        loader->EnableHook(refresh)!=DK2ML_OK) return false;

    // The equipment handler continues updating the UI after the inventory refresh.
    void *equip=gmo_require_symbol("GameGUI::Customize_OnActuallyEquipItem");
    if (!equip || loader->CreateSafeHook(equip,gmo_equip_pre,gmo_equip_post,NULL)!=DK2ML_OK ||
        loader->EnableHook(equip)!=DK2ML_OK)
        loader->Log("GMO compatibility: slot visibility after equipping unavailable.");
    return true;
}
