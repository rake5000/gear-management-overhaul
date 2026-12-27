#ifndef GMO_EQUIPMENT_HOVER_TOOLTIP_H
#define GMO_EQUIPMENT_HOVER_TOOLTIP_H

/* Read-only equipment tooltip. The stable inventory and picker XML stay
 * exactly as shipped. The game already tracks which item is under the
 * cursor; ImGui positions and draws the tooltip without modifying any
 * loaded GUI item or input behavior. */
static const bool *eh_dev_mode;
static int eh_hover_offset=-1,eh_text_offset=-1,eh_weapon_name_offset=-1;
static void *eh_text_vtable;
static void (*eh_set_tooltip)(const char *,...);
static const void *(*eh_default_scope)(const void *);
static const void *(*eh_default_ammo)(const void *);

static bool eh_small_slot(int i) {
    return (i>=1 && i<=3) || (i>=5 && i<=7) || i==9;
}
static const char *eh_slot_title(int i) {
    switch(i){
    case 1:case 5:return "Optic";
    case 2:case 6:return "Ammunition";
    case 3:case 7:return "Muzzle";
    case 9:return "Night vision";
    default:return "Equipment";
    }
}
static const void *eh_lookup(const char *id) {
    return id && *id && object_library && *object_library?get_equipment(*object_library,id):NULL;
}
/* The inventory refresh uses the weapon's default scope/ammo template when
 * an explicit attachment is absent. Its muzzle control represents the
 * equipped weapon variant (suppressedSwitch/suppressedImg), not an
 * invented separate suppressor item. */
static const void *eh_equipped(const void *trooper,int i,char id[PM_TEXT],bool *muzzle_variant) {
    id[0]=0;
    *muzzle_variant=false;
    if(!trooper || i<0 || i>=PM_EQUIPMENT)return NULL;
    if(pm_read_static(slot_at(trooper,pm_inventory_slots[i]),string_offset,id,PM_TEXT) && *id)
        return eh_lookup(id);
    id[0]=0;
    if(!eh_small_slot(i) || i==9)return NULL;
    int parent=i<4?0:4;
    char weapon_id[PM_TEXT]={0};
    if(!pm_read_static(slot_at(trooper,pm_inventory_slots[parent]),string_offset,weapon_id,sizeof weapon_id) || !*weapon_id)
        return NULL;
    const void *weapon=eh_lookup(weapon_id);
    if(i-parent==3){
        memcpy(id,weapon_id,sizeof weapon_id);
        *muzzle_variant=true;
        return weapon;
    }
    if(!weapon || !sc_muzzle_swap_ready || gmo_item_type(weapon)!=sc_firearm_type ||
       eh_weapon_name_offset<0 || !sc_fallback_ready)return NULL;
    const void *(*get_default)(const void *)=i-parent==1?eh_default_scope:eh_default_ammo;
    const void *item=get_default?get_default((const unsigned char *)weapon+eh_weapon_name_offset):NULL;
    const char *name=item?pm_pointer(item,sc_item_name):NULL;
    if(name && *name && strnlen(name,PM_TEXT)<PM_TEXT)snprintf(id,PM_TEXT,"%s",name);
    return item;
}

static bool eh_format(char *out,size_t cap,bool small,bool dev,const char *name,const char *id) {
    if(!cap)return false;
    out[0]=0;
    if(small && name && *name){
        if(dev && id && *id)snprintf(out,cap,"%s\nID: %s",name,id);
        else snprintf(out,cap,"%s",name);
    }else if(dev && id && *id)snprintf(out,cap,"ID: %s",id);
    return *out!=0;
}
static bool eh_slot_text(const void *trooper,int i,bool dev,char *out,size_t cap) {
    bool small=eh_small_slot(i);
    if(!small && !dev)return false;
    char id[PM_TEXT];bool variant=false;
    const void *item=eh_equipped(trooper,i,id,&variant);
    const char *name=small && item && sc_fallback_ready?sc_display_text(item,sc_item_tooltip):NULL;
    char label[256];
    if(small){
        if(name && variant){
            snprintf(label,sizeof label,"Muzzle: %s",name);
            name=label;
        }else if(!name || !*name){
            snprintf(label,sizeof label,"%s%s",eh_slot_title(i),*id?"":": Empty");
            name=label;
        }
    }
    return eh_format(out,cap,small,dev,name,id);
}

/* An equipment list item owns a direct #id child. Do not search recursively
 * through a list or grid, which would return an unrelated first card. */
static const char *eh_picker_id(void *item) {
    if(!eh_text_vtable || eh_text_offset<0 || !loader->GuiChildren || !loader->GuiName)return NULL;
    void *children[32];
    int count=loader->GuiChildren(item,children,32);
    if(count<0 || count>32)return NULL;
    for(int j=0;j<count;j++){
        void *child=children[j];
        const char *name=child?loader->GuiName(child):NULL;
        if(name && !strcmp(name,"#id") && *(void **)child==eh_text_vtable)
            return pm_pointer(child,eh_text_offset);
    }
    return NULL;
}
static bool eh_within(void *item,void *screen) {
    for(int n=0;item && n<24;n++,item=loader->GuiParent(item))
        if(item==screen)return true;
    return false;
}
static bool eh_hover_text(void *item,void *screen,const void *trooper,bool dev,char *out,size_t cap) {
    if(!item || !screen || !loader->GuiName || !loader->GuiParent || !eh_within(item,screen))return false;
    for(int depth=0;item && item!=screen && depth<16;depth++,item=loader->GuiParent(item)){
        const char *key=loader->GuiName(item);
        // Keep native tooltips on RAC widgets and the existing slot-action buttons.
        if(key && (!strncmp(key,"#r5k_slot_",10) || !strncmp(key,"#rac_",5)))return false;
        if(key)for(int i=0;i<PM_EQUIPMENT;i++)if(!strcmp(key,pm_slot_keys[i]))
            return eh_slot_text(trooper,i,dev,out,cap);
        if(dev){
            const char *id=eh_picker_id(item);
            if(id && *id)return eh_format(out,cap,false,true,NULL,id);
        }
    }
    return false;
}
static void eh_frame(const DK2ML_Event *event,void *user) {
    (void)event;(void)user;
    if(!eh_set_tooltip || !pm_gui_manager || !*pm_gui_manager ||
       !pm_imgui_context || !*pm_imgui_context || pm_open ||
       (loader->IsGameFocused && !loader->IsGameFocused()))return;
    void *screen=pm_gear_screen();
    if(!screen)return;
    void *hover=pm_pointer(*pm_gui_manager,eh_hover_offset);
    const void *trooper=pm_pointer(*pm_game_gui,pm_gui_selected);
    char text[384];
    if(eh_hover_text(hover,screen,trooper,eh_dev_mode && *eh_dev_mode,text,sizeof text))
        eh_set_tooltip("%s",text);
}
static int eh_field(const char *type,const char *field,size_t size) {
    int off=loader->GetFieldOffset(type,field);
    return off>=0 && (size_t)off+size<=loader->GetTypeSize(type)?off:-1;
}
static void eh_init(void) {
    eh_dev_mode=(const bool *)loader->ResolveSymbol("?devMode@Options@@2_NA");
    if(!eh_dev_mode)eh_dev_mode=(const bool *)loader->ResolveSymbol("Options::devMode");
    eh_hover_offset=eh_field("GUIManager","m_pHoverItem",sizeof(void *));
    eh_text_offset=eh_field("GUI::StaticText","m_text",sizeof(const char *));
    eh_text_vtable=loader->ResolveSymbol("??_7StaticText@GUI@@6B@");
    eh_weapon_name_offset=eh_field("Equipment_Template","name",loader->GetTypeSize("HashedString"));
    eh_default_scope=(const void *(*)(const void *))loader->ResolveSymbol("?GetDefaultScopeForFirearm@EquipmentHelpers@@YAAEBVEqpScope_Template@@AEBVHashedString@@@Z");
    eh_default_ammo=(const void *(*)(const void *))loader->ResolveSymbol("?GetDefaultAmmoForFirearm@EquipmentHelpers@@YAAEBVEqpAmmo_Template@@AEBVHashedString@@@Z");
    eh_set_tooltip=(void (*)(const char *,...))loader->ResolveSymbol("?SetTooltip@ImGui@@YAXPEBDZZ");
    if(!eh_set_tooltip)eh_set_tooltip=(void (*)(const char *,...))loader->ResolveSymbol("ImGui::SetTooltip");
    if(eh_hover_offset<0 || !eh_set_tooltip || !loader->GuiParent || !loader->GuiName ||
       loader->Subscribe(DK2ML_EVENT_FRAME,eh_frame,NULL)!=DK2ML_OK)
        loader->Log("GMO: equipment hover tooltip unavailable.");
}
#endif
