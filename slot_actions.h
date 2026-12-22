/* Slot actions use the same roster, equip definitions and refresh path as presets. */
#ifndef R5K_SLOT_ACTIONS_H
#define R5K_SLOT_ACTIONS_H
#include <stdlib.h>

typedef struct { int slot; char names[4][PM_TEXT]; } SC_Bundle;
typedef struct { unsigned change, blocked, same; bool targets[PM_MEMBERS]; } SC_Plan;
static SC_Bundle sc_clipboard={.slot=-1},sc_source;
static SC_Plan sc_preview;
static bool sc_ready,sc_confirm;
static int sc_unlocks_offset,sc_stars_offset,sc_empty_type;
static const void *sc_global_unlocks;
static int sc_global_data_offset, sc_global_count_offset, sc_global_name_offset;
static unsigned sc_global_entry_size;
static void *sc_owner;
static const void *sc_unit;
static char sc_status[128];

static int sc_span(int slot) { return slot==0 || slot==4 ? 4 : 1; }
static bool sc_menu_slot(int slot) { return slot==0 || slot==4 || (slot>=8 && slot<PM_EQUIPMENT); }

static bool sc_capture(const void *trooper,int slot,SC_Bundle *out) {
    if(!trooper || !sc_menu_slot(slot))return false;
    SC_Bundle b={.slot=slot};
    for(int i=0;i<sc_span(slot);++i)
        if(!pm_read_static(slot_at(trooper,pm_inventory_slots[slot+i]),string_offset,b.names[i],PM_TEXT))return false;
    *out=b;return true;
}
static bool sc_matches(const void *target,const SC_Bundle *b) {
    SC_Bundle current;
    return sc_capture(target,b->slot,&current) && !memcmp(current.names,b->names,sizeof b->names);
}
static void sc_store_item(void *trooper,int slot,const char *name) {
    unsigned char *dest=(unsigned char *)trooper+(slot_at(trooper,pm_inventory_slots[slot])-(const unsigned char *)trooper);
    memset(dest,0,string_size);
    strcpy((char *)dest+string_offset,name);
    uint32_t hash=pm_hash(name);
    memcpy(dest+hash_offset,&hash,sizeof hash);
}
static void sc_write(void *target,const SC_Bundle *b) {
    for(int i=0;i<sc_span(b->slot);++i)sc_store_item(target,b->slot+i,b->names[i]);
}
static bool sc_has_unlock(const void *list, int data_offset, int count_offset,
                          unsigned stride, int name_offset, const char *name) {
    if (!list) return false;
    int count;
    memcpy(&count, (const unsigned char *)list + count_offset, sizeof count);
    const unsigned char *entries = pm_pointer(list, data_offset);
    if (!entries || count < 1 || count > 100000) return false;
    for (int i = 0; i < count; ++i) {
        char entry_name[PM_TEXT];
        if (pm_read_static(entries + (size_t)i * stride, name_offset, entry_name, sizeof entry_name)
            && !strcmp(entry_name, name)) return true;
    }
    return false;
}
static bool sc_unlocked(const void *equipment, const void *unlocks, const char *name) {
    unsigned stars, honors;
    memcpy(&stars, (const unsigned char *)equipment + sc_stars_offset, sizeof stars);
    memcpy(&honors, (const unsigned char *)equipment + unlock_cost_offset, sizeof honors);
    return (!stars || sc_has_unlock(sc_global_unlocks, sc_global_data_offset, sc_global_count_offset,
                                    sc_global_entry_size, sc_global_name_offset, name))
        && (!honors || sc_has_unlock(unlocks, list_data_offset, list_count_offset,
                                     string_size, string_offset, name));
}
static bool sc_in_picker(const void *trooper,int slot,const void *item) {
    enum { CAPACITY=512 };
    const void *buffer[CAPACITY];
    GMO_Choices choices={CAPACITY,buffer,0,true};
    gmo_choices(trooper,pm_slot_keys[slot],&choices);
    if(choices.items!=buffer || choices.count<0 || choices.count>CAPACITY)return false;
    if(gmo_crowbar_picker_ready && !strcmp(pm_slot_keys[slot],"SupportGear3"))gmo_offer_crowbar(&choices);
    for(int i=0;i<choices.count;++i)
        if(buffer[i]==item || (!item && buffer[i] && gmo_item_type(buffer[i])==sc_empty_type))return true;
    return false;
}
/* Evaluate dependent pickers with the proposed weapon on a disposable roster
 * snapshot. Do not touch the live trooper until the whole bundle qualifies. */
static bool sc_reject(int slot,const char *name,const char *reason) {
    if(loader)loader->Log("GMO slot check: %s '%s' rejected: %s",pm_slot_keys[slot],name,reason);
    return false;
}
static bool sc_eligible(const void *target,const void *unlocks,const SC_Bundle *b,void *scratch) {
    if(!object_library || !*object_library || !gmo_choices)
        return sc_reject(b->slot,b->names[0],"equipment lookup or picker unavailable");
    const int count=sc_span(b->slot);
    if(count==4) {
        memcpy(scratch,target,trooper_size);
        for(int i=1;i<4;++i)sc_store_item(scratch,b->slot+i,"");
    }
    for(int i=0;i<count;++i) {
        const int slot=b->slot+i;
        const char *name=b->names[i];
        if(*name) {
            const void *item=get_equipment(*object_library,name);
            if(!item)return sc_reject(slot,name,"equipment definition not found");
            if(!sc_unlocked(item,unlocks,name))return sc_reject(slot,name,"unlock check failed");
            // A suppressed variant can be stored in the main weapon slot
            // even though it is selected via the muzzle picker.
            if(count==4 && !i) {
                if(!can_use(item,target))return sc_reject(slot,name,"weapon rejected by compatibility check");
            } else if(!sc_in_picker(count==4?scratch:target,slot,item))
                return sc_reject(slot,name,"not offered by picker");
        } else if(!i && *((const char *)slot_at(target,pm_inventory_slots[slot])+string_offset) &&
                  !sc_in_picker(target,slot,NULL))return sc_reject(slot,"Empty","not offered by picker");
        if(count==4)sc_store_item(scratch,slot,name);
    }
    return true;
}
static const void *sc_unit_unlocks(void) {
    return (const unsigned char *)pm_live_squad+sc_unlocks_offset;
}
static bool sc_make_plan(SC_Plan *plan) {
    memset(plan,0,sizeof *plan);
    void *scratch=malloc(trooper_size);
    if(!scratch)return false;
    for(int i=0;i<pm_context.count;++i) {
        const void *target=pm_live_roster+(size_t)i*trooper_size;
        if(target==sc_owner)continue;
        if(sc_matches(target,&sc_source))++plan->same;
        else if(sc_eligible(target,sc_unit_unlocks(),&sc_source,scratch)) {plan->targets[i]=true;++plan->change;}
        else ++plan->blocked;
    }
    free(scratch);return true;
}
static void sc_save_refresh(void) {
    pm_roster_save();
    void *screen=pm_pointer(*pm_game_gui,pm_gui_screen);
    pm_update_inventory(pm_live_selected,loader->GuiFind(screen,"#inventory_panel"));
    pm_update_stats(pm_live_selected,pm_live_squad,false,screen);
}
static const char *sc_slot_label(int slot) {
    static const char *const labels[PM_EQUIPMENT]={
        "Primary weapon",NULL,NULL,NULL,"Secondary weapon",NULL,NULL,NULL,
        "Helmet","Night vision","Armor","Utility pouch 1","Utility pouch 2",
        "Support gear 1","Support gear 2","Support gear 3",
        "Custom 1","Custom 2","Custom 3","Custom 4","Custom 5","Custom 6","Custom 7","Custom 8","Custom 9"
    };
    return labels[slot];
}
static void sc_frame(void) {
    if(!pm_get_context() || pm_live_selected!=sc_owner || pm_live_squad!=sc_unit) {sc_open=false;return;}
    pm_capture_input(true);
    if(pm_begin("Equipment slot##r5k_gmo_slot",&sc_open,pm_window_flags)) {
        const int slot=sc_source.slot;
        pm_text("%s",sc_slot_label(slot));
        pm_text("%s",*sc_source.names[0]?sc_source.names[0]:"Empty");
        if(sc_span(slot)==4) {
            static const char *const parts[]={"","Optic","Ammo","Muzzle"};
            for(int i=1;i<4;++i)if(*sc_source.names[i])pm_text("%s: %s",parts[i],sc_source.names[i]);
        }
        if(sc_confirm) {
            pm_text("Apply to %u troopers in this unit",sc_preview.change);
            pm_text("%u incompatible or unavailable, %u already match",sc_preview.blocked,sc_preview.same);
            if(sc_preview.change && pm_button("Confirm apply")) {
                SC_Plan checked;
                if(!sc_make_plan(&checked))strcpy(sc_status,"Could not verify the unit.");
                else if(checked.change!=sc_preview.change || checked.blocked!=sc_preview.blocked ||
                        checked.same!=sc_preview.same || memcmp(checked.targets,sc_preview.targets,sizeof checked.targets)) {
                    sc_preview=checked;strcpy(sc_status,"Eligibility changed. Review the updated preview.");
                } else {
                    for(int i=0;i<pm_context.count;++i)
                        if(checked.targets[i])sc_write(pm_live_roster+(size_t)i*trooper_size,&sc_source);
                    if(checked.change)sc_save_refresh();
                    snprintf(sc_status,sizeof sc_status,"Applied to %u troopers.",checked.change);
                    sc_confirm=false;
                }
            }
            if(pm_button("Cancel preview"))sc_confirm=false;
        } else {
            if(pm_button("Copy this slot")) {sc_clipboard=sc_source;strcpy(sc_status,"Slot copied.");}
            if(sc_clipboard.slot==slot) {
                pm_text("Clipboard: %s",*sc_clipboard.names[0]?sc_clipboard.names[0]:"Empty");
                if(pm_button("Paste into this slot")) {
                    if(sc_matches(sc_owner,&sc_clipboard))strcpy(sc_status,"This slot already matches.");
                    else {
                        void *scratch=malloc(trooper_size);
                        if(scratch && sc_eligible(sc_owner,sc_unit_unlocks(),&sc_clipboard,scratch)) {
                            sc_write(sc_owner,&sc_clipboard);sc_save_refresh();sc_source=sc_clipboard;
                            strcpy(sc_status,"Slot pasted.");
                        } else strcpy(sc_status,"Cannot equip the full slot. Nothing changed.");
                        free(scratch);
                    }
                }
            } else if(sc_clipboard.slot>=0)pm_text("Clipboard holds a different slot.");
            if(pm_button("Apply to eligible troopers in this unit...")) {
                sc_status[0]=0;
                sc_confirm=sc_make_plan(&sc_preview);
                if(!sc_confirm)strcpy(sc_status,"Could not verify the unit.");
            }
        }
        if(sc_status[0])pm_text("%s",sc_status);
        if(pm_button("Close"))sc_open=false;
    }
    pm_end();
}
static void sc_open_menu(void *item,float x,float y,void *user) {
    (void)item;(void)x;(void)y;
    const int slot=(int)(uintptr_t)user;
    if(!sc_menu_slot(slot))return;
    if(loader)loader->Log("GMO slot menu: %s clicked",pm_slot_keys[slot]);
    if(pm_open || !pm_get_context() || !sc_capture(pm_live_selected,slot,&sc_source)) {
        sc_reject(slot,"","menu context or source unavailable");
        return;
    }
    sc_owner=pm_live_selected;sc_unit=pm_live_squad;
    sc_confirm=false;sc_status[0]=0;sc_open=true;pm_capture_input(true);
}
static void sc_bind(void *screen) {
    sc_open=false;
    if(!sc_ready)return;
    void *inventory=loader->GuiFind(screen,"#inventory_panel");
    if(!inventory)return;
    for(int i=0;i<PM_EQUIPMENT;++i)if(sc_menu_slot(i)) {
        char name[64];snprintf(name,sizeof name,"#r5k_slot_%s",pm_slot_keys[i]);
        void *button=loader->GuiFind(inventory,name);
        if(button && loader->GuiSetCallback(button,pm_click_event,sc_open_menu,(void *)(uintptr_t)i)==DK2ML_OK)
            loader->GuiShow(button,1);
    }
}
static void sc_init(void) {
    sc_unlocks_offset=gmo_require_field("Roster::Squad","unlockedEquipment");
    sc_stars_offset=gmo_require_field("Equipment_Template","unlockCost");
    sc_global_unlocks = gmo_require_symbol("UnlockedSaves::g_unlockedItems");
    sc_global_data_offset = gmo_require_field("List<UnlockedSaves::sItem>", "m_list");
    sc_global_count_offset = gmo_require_field("List<UnlockedSaves::sItem>", "m_elements");
    sc_global_name_offset = gmo_require_field("UnlockedSaves::sItem", "name");
    sc_global_entry_size = gmo_require_size("UnlockedSaves::sItem");
    if (sc_global_name_offset >= 0) sc_global_name_offset += string_offset;
    int64_t empty;
    sc_ready=sc_global_unlocks && sc_global_data_offset>=0 && sc_global_count_offset>=0 &&
             sc_global_name_offset>=0 &&
             (unsigned)sc_global_name_offset+PM_TEXT<=sc_global_entry_size && gmo_choices && sc_unlocks_offset>=0 && sc_stars_offset>=0 &&
             gmo_require_enum("EquipmentType::eType","EMPTY",&empty)==DK2ML_OK;
    if(sc_ready)sc_empty_type=(int)empty;
    if(!sc_ready)loader->Log("GMO slot actions unavailable.");
}
#endif
