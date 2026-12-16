#undef NDEBUG
#include <assert.h>
#include "gear_management.c"

static int screen,panel,shown[PM_EQUIPMENT],empty=19,locked=8;
static void *library=&panel;
static char roster[2][PM_EQUIPMENT][PM_TEXT];
static unsigned queries,changes;
static void *find_slot(void *under,const char *name) {
    if (!under && !strcmp(name,"Customization_Screen")) return &screen;
    if (under==&screen && !strcmp(name,"#inventory_panel")) return &panel;
    assert(under==&panel);
    for (int i=0;i<PM_EQUIPMENT;++i)
        if (!strcmp(name,pm_slot_keys[i])) return &shown[i];
    return NULL;
}
static int is_shown(void *slot) {return *(int *)slot;}
static void show_slot(void *slot,int value) {*(int *)slot=value; ++changes;}
static const void *lookup_item(const void *lib,const char *name) {
    assert(lib==library);
    if (!strcmp(name,"EmptyUtility") || !strcmp(name,"ModPlaceholder")) return &empty;
    if (!strcmp(name,"RosterOnly")) return &locked;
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
    puts("PASS: empty slots, placeholders, locked and equipped choices, panel scope, native children and trooper switching.");
    return 0;
}
