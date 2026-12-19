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

static int gmo_item_type(const void *item) {
    int type;
    memcpy(&type,(const unsigned char *)item+gmo_type_offset,sizeof type);
    return type;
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
    for (int i=0;i<choices.count;++i)
        if (!buffer[i] || gmo_item_type(buffer[i])!=empty_type) return true;
    return false;
}

/* Temporary #40 diagnosis. Read only the first matching Ranger Assault
 * loadout in each of the equipped and empty states. */
static void gmo_trace_ranger_crowbar(const void *trooper,int index) {
    static unsigned seen;
    if(seen==3 || !pm_get_squad || !gmo_choices || !can_use)return;
    const void *squad=pm_get_squad(trooper);
    char unit[PM_TEXT],class_id[PM_TEXT],equipped[PM_TEXT];
    if(!squad || !pm_read_static(squad,pm_squad_unit+string_offset,unit,sizeof unit) ||
       strcmp(unit,"Rangers") || !pm_read_static(trooper,pm_class_offset+string_offset,class_id,sizeof class_id) ||
       strcmp(class_id,"Assault") ||
       !pm_read_static(slot_at(trooper,pm_inventory_slots[index]),string_offset,equipped,sizeof equipped))return;
    unsigned state=!strcmp(equipped,"Crowbar")?1u:!equipped[0]||!strcmp(equipped,"EmptySupportGear3")?2u:0u;
    if(!state || (seen&state))return;
    seen|=state;

    const void *crowbar=get_equipment(*object_library,"Crowbar");
    unsigned unlock_cost=0;
    if(crowbar)memcpy(&unlock_cost,(const unsigned char *)crowbar+unlock_cost_offset,sizeof unlock_cost);
    enum { CAPACITY=256 };
    const void *items[CAPACITY];
    GMO_Choices choices={CAPACITY,items,0,true};
    gmo_choices(trooper,pm_slot_keys[index],&choices);
    bool valid=choices.items==items && choices.count>=0 && choices.count<CAPACITY;
    bool listed=false;
    if(valid && crowbar)for(int i=0;i<choices.count;++i)if(items[i]==crowbar) {listed=true;break;}
    loader->Log("GMO crowbar trace: Ranger Assault SupportGear3 state=%s resolved=%d can_use=%d unlock_cost=%u choices=%d listed=%d.",
                state==1?"equipped":"empty",crowbar!=NULL,crowbar?(int)can_use(crowbar,trooper):-1,
                unlock_cost,valid?choices.count:-1,listed);
}

static int gmo_inventory_pre(DK2ML_Regs *regs,void *user) {
    (void)user;
    regs->scratch[0]=DK2ML_Arg(regs,0);
    regs->scratch[1]=DK2ML_Arg(regs,1);
    return DK2ML_CALL_ORIGINAL;
}

static void gmo_inventory_post(DK2ML_Regs *regs,void *user) {
    (void)user;
    const void *trooper=(const void *)(uintptr_t)regs->scratch[0];
    void *panel=(void *)(uintptr_t)regs->scratch[1];
    if (!layout_active || !trooper || !panel || !*object_library) return;
    void *screen=loader->GuiFind(NULL,"Customization_Screen");
    if (!screen || loader->GuiFind(screen,"#inventory_panel")!=panel) return;
    const void *empty=get_equipment(*object_library,"EmptyUtility");
    int empty_type=empty ? gmo_item_type(empty) : -1;
    for (int i=0;i<PM_EQUIPMENT;++i) {
        const char *key=pm_slot_keys[i];
        // DK2 owns dependent controls, including implicit defaults that
        // need not appear in the roster. Some picker paths require a parent.
        if (strstr(key,"Scope") || strstr(key,"Ammo") || strstr(key,"Muzzle") ||
            !strcmp(key,"HelmetNVG")) continue;
        if(!strcmp(key,"SupportGear3"))gmo_trace_ranger_crowbar(trooper,i);
        void *slot=loader->GuiFind(panel,key);
        if (!slot) continue;
        bool show=!empty || gmo_slot_visible(trooper,i,empty_type);
        if (!!loader->GuiIsShown(slot)!=show) loader->GuiShow(slot,show);
    }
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
    void *refresh=(void *)pm_update_inventory;
    return gmo_choices && loader->CreateSafeHook(refresh,gmo_inventory_pre,gmo_inventory_post,NULL)==DK2ML_OK &&
           loader->EnableHook(refresh)==DK2ML_OK;
}
