#undef NDEBUG
#include <assert.h>
#include "gear_management.c"

static int screen,panel,shown[PM_EQUIPMENT],empty=19,locked=8;
static void *library=&panel;
typedef struct { void *screen, *selected; } TestCustomization;
static TestCustomization customization;
static void *game_gui=&customization;
static char roster[2][PM_EQUIPMENT][PM_TEXT];
static unsigned queries,changes;
static int crowbar=23;
static bool stock_crowbar_available;
static void *find_slot(void *under,const char *name) {
    if (!under && !strcmp(name,"Customization_Screen")) return &screen;
    if (under==&screen && !strcmp(name,"#inventory_panel")) return &panel;
    assert(under==&panel);
    for (int i=0;i<PM_EQUIPMENT;++i)
        if (!strcmp(name,pm_slot_keys[i])) return &shown[i];
    return NULL;
}
static int screen_shown=1;
static int is_shown(void *slot) {return slot==&screen ? screen_shown : *(int *)slot;}
static void show_slot(void *slot,int value) {*(int *)slot=value; ++changes;}
static const void *lookup_item(const void *lib,const char *name) {
    assert(lib==library);
    if (!strcmp(name,"EmptyUtility") || !strcmp(name,"ModPlaceholder")) return &empty;
    if (!strcmp(name,"RosterOnly")) return &locked;
    if (stock_crowbar_available && !strcmp(name,"Crowbar")) return &crowbar;
    return NULL;
}
static void choices(const void *trooper,const char *key,GMO_Choices *out) {
    assert(out->borrowed && out->capacity>=2 && !out->count);
    ++queries;
    if (!strcmp(key,"Custom1")) return;
    if (!strcmp(key,"Custom2")) {out->count=out->capacity;return;}
    out->items[out->count++]=&empty;
    if (!strcmp(key,"Custom3") || trooper==roster[1]) out->items[out->count++]=&locked;
}
static void refresh(void *trooper,void *inventory) {
    DK2ML_Regs regs={.rcx=(uintptr_t)trooper,.rdx=(uintptr_t)inventory};
    assert(gmo_inventory_pre(&regs,NULL)==DK2ML_CALL_ORIGINAL);
    regs.rcx=regs.rdx=0;
    gmo_inventory_post(&regs,NULL);
}
static void test_equip_visibility(void) {
    pm_game_gui=&game_gui;
    pm_gui_screen=offsetof(TestCustomization,screen);
    pm_gui_selected=offsetof(TestCustomization,selected);
    customization.screen=&screen;
    customization.selected=roster[0];

    DK2ML_Regs regs={.r8=(uintptr_t)roster[0]};
    assert(gmo_equip_pre(&regs,NULL)==DK2ML_CALL_ORIGINAL);
    regs.r8=0;
    refresh(roster[0],&panel);
    assert(!shown[16] && !shown[24]);
    strcpy(roster[0][24],"RosterOnly");
    for (int i=0;i<PM_EQUIPMENT;++i) shown[i]=1;
    gmo_equip_post(&regs,NULL);
    assert(!shown[16] && shown[24] && shown[18] && shown[9]);

    roster[0][24][0]=0;
    customization.selected=roster[1];
    gmo_equip_post(&regs,NULL);
    assert(shown[24]);
    customization.selected=roster[0];
    screen_shown=0;
    gmo_equip_post(&regs,NULL);
    assert(shown[24]);
    screen_shown=1;
    gmo_equip_post(&regs,NULL);
    assert(!shown[24]);
}
int main(void) {
    static const DK2ML_API api={.GuiFind=find_slot,.GuiIsShown=is_shown,.GuiShow=show_slot};
    loader=&api; object_library=&library; get_equipment=lookup_item;
    string_size=PM_TEXT; gmo_choices=choices;
    for (int i=0;i<PM_EQUIPMENT;++i) {pm_inventory_slots[i]=i;shown[i]=1;}
    strcpy(roster[0][15],"RosterOnly");
    strcpy(roster[0][14],"Missing");
    strcpy(roster[0][24],"ModPlaceholder");
    refresh(roster[0],&panel);
    layout_active=true;
    refresh(roster[0],&screen);
    assert(!queries && !changes);
    refresh(roster[0],&panel);
    assert(queries==16 && changes==14);
    assert(!shown[16] && shown[17] && shown[18] && !shown[24]);
    assert(shown[14] && shown[15] && !shown[13]);
    assert(shown[1] && shown[2] && shown[3] && shown[9]);
    refresh(roster[0],&panel);
    assert(changes==14);
    refresh(roster[1],&panel);
    assert(changes==27 && shown[24] && shown[13] && !shown[16]);
    strcpy(roster[0][24],"RosterOnly");
    refresh(roster[0],&panel);
    assert(shown[24] && !shown[13]);
    roster[0][24][0]=0;
    refresh(roster[0],&panel);
    assert(!shown[24]);
    test_equip_visibility();
    // The slot and picker share one augmentation rule, with no unit check.
    stock_crowbar_available=true;
    gmo_crowbar_picker_ready=true;
    assert(gmo_slot_visible(roster[0],15,empty));
    const void *items[3]={&empty,NULL,NULL};
    GMO_Choices list={3,items,1,false};
    DK2ML_Regs picker={.rcx=(uintptr_t)roster[0],.rdx=(uintptr_t)"SupportGear2",.r8=(uintptr_t)&list};
    assert(gmo_choices_pre(&picker,NULL)==DK2ML_CALL_ORIGINAL);gmo_choices_post(&picker,NULL);
    assert(list.count==1 && !items[1]);
    picker.rdx=(uintptr_t)"SupportGear3";
    assert(gmo_choices_pre(&picker,NULL)==DK2ML_CALL_ORIGINAL);gmo_choices_post(&picker,NULL);
    assert(list.count==2 && items[0]==&empty && items[1]==&crowbar && !items[2]);
    gmo_choices_post(&picker,NULL);assert(list.count==2 && !items[2]);

    // Full native output must not be reallocated or overwritten.
    items[1]=&locked;list.capacity=2;
    gmo_choices_post(&picker,NULL);assert(list.count==2 && items[1]==&locked && !items[2]);
    list.capacity=3;layout_active=false;
    assert(gmo_choices_pre(&picker,NULL)==DK2ML_CALL_ORIGINAL);gmo_choices_post(&picker,NULL);
    assert(list.count==2 && !items[2]);
    char hover_text[128];
    assert(eh_small_slot(1)&&eh_small_slot(9)&&!eh_small_slot(0));
    assert(eh_format(hover_text,sizeof hover_text,true,false,"Aimpoint T2","test_optic")&&!strcmp(hover_text,"Aimpoint T2"));
    assert(eh_format(hover_text,sizeof hover_text,true,true,"Aimpoint T2","test_optic")&&!strcmp(hover_text,"Aimpoint T2\nID: test_optic"));
    assert(eh_format(hover_text,sizeof hover_text,false,true,NULL,"test_weapon")&&!strcmp(hover_text,"ID: test_weapon"));
    assert(!eh_format(hover_text,sizeof hover_text,false,false,NULL,"test_weapon"));
    puts("PASS: empty slots, placeholders, locked and equipped choices, panel scope, native children, trooper switching, equipment selection, and stock crowbar picker.");
    return 0;
}
