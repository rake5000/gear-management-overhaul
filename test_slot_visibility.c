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

typedef struct DevLabelNode {
    const char *name;
    int shown,count;
    struct DevLabelNode **children;
    char text[PM_TEXT];
} DevLabelNode;
static unsigned dev_label_changes;
static void *dev_label_find(void *under,const char *name) {
    DevLabelNode *p=under;
    if(!p)return NULL;
    for(int i=0;i<p->count;i++){
        DevLabelNode *ch=p->children[i];
        if(!strcmp(ch->name,name))return ch;
        void *nested=dev_label_find(ch,name);
        if(nested)return nested;
    }
    return NULL;
}
static int dev_label_children(void *item,void **out,int capacity) {
    DevLabelNode *p=item;
    for(int i=0;i<p->count&&i<capacity;i++)out[i]=p->children[i];
    return p->count;
}
static int dev_label_shown(void *item) {return ((DevLabelNode *)item)->shown;}
static void dev_label_show(void *item,int shown) {
    DevLabelNode *p=item;assert(!strcmp(p->name,"#id")||!strncmp(p->name,"#r5k_dev_item_",14));
    p->shown=shown;++dev_label_changes;
}
static DK2ML_Status dev_label_set_text(void *item,const char *name) {
    DevLabelNode *p=item;
    assert(strlen(name)<sizeof p->text);
    strcpy(p->text,name);return DK2ML_OK;
}
static void test_developer_item_names(void) {
    const DK2ML_API *saved=loader;
    static const DK2ML_API api={
        .GuiFind=dev_label_find,.GuiChildren=dev_label_children,
        .GuiIsShown=dev_label_shown,.GuiShow=dev_label_show,.GuiSetText=dev_label_set_text
    };
    loader=&api;
    DevLabelNode sort={.name="#sortid"},stock_id={.name="#id"};
    DevLabelNode *stock_card_children[]={&stock_id,&sort};
    DevLabelNode stock_card={.name="stock item",.shown=1,.count=2,.children=stock_card_children};
    // UIe hides the parent list but preserves each child's own shown flag.
    DevLabelNode spacer={.name="scrollbar"};
    DevLabelNode *stock_children[70];
    for(int i=0;i<70;i++)stock_children[i]=&spacer;
    stock_children[69]=&stock_card;
    DevLabelNode stock={.name="#equipment_list_parent",.count=70,.children=stock_children};
    DevLabelNode icon={.name="#dk2ml_ep_cell_iconbox"},grid_id={.name="#id"};
    DevLabelNode *grid_card_children[]={&icon,&grid_id};
    DevLabelNode grid_card={.name="grid card",.shown=1,.count=2,.children=grid_card_children};
    DevLabelNode other_id={.name="#id",.shown=1};
    DevLabelNode *header_children[]={&other_id};
    DevLabelNode header={.name="header",.shown=1,.count=1,.children=header_children};
    DevLabelNode *grid_children[]={&grid_card,&header};
    DevLabelNode grid={.name="#dk2ml_ep_grid",.shown=1,.count=2,.children=grid_children};
    gmo_dev_names_sync(&stock,&grid);
    assert(!stock_id.shown&&!grid_id.shown&&other_id.shown&&!dev_label_changes);
    sort.shown=1;
    gmo_dev_names_sync(&stock,&grid);
    assert(stock_id.shown&&grid_id.shown&&other_id.shown&&dev_label_changes==2);
    gmo_dev_names_sync(&stock,&grid);
    assert(dev_label_changes==2);
    // Grid cards can be recycled; likewise the native flag can turn off.
    grid_id.shown=0;
    gmo_dev_names_sync(&stock,&grid);
    assert(grid_id.shown&&dev_label_changes==3);
    sort.shown=0;
    gmo_dev_names_sync(&stock,&grid);
    assert(!stock_id.shown&&!grid_id.shown&&other_id.shown&&dev_label_changes==5);
    // No UIe/standalone grid: the unmodified stock path still works.
    sort.shown=1;
    gmo_dev_names_sync(&stock,NULL);
    assert(stock_id.shown&&!grid_id.shown&&dev_label_changes==6);
    // Native mode is authoritative even when the sort-ID widget has not appeared.
    bool mode=true;gmo_dev_mode=&mode;sort.shown=0;
    assert(gmo_dev_names_sync(&stock,&grid)&&stock_id.shown&&grid_id.shown);
    mode=false;sort.shown=1;
    assert(!gmo_dev_names_sync(&stock,&grid)&&!stock_id.shown&&!grid_id.shown);
    gmo_dev_mode=NULL;

    DevLabelNode primary_id={.name="#r5k_dev_item_PrimaryWeapon"};
    DevLabelNode scope_id={.name="#r5k_dev_item_PrimaryWeaponScope"};
    DevLabelNode *scopes[]={&scope_id};
    DevLabelNode scope={.name="PrimaryWeaponScope",.shown=1,.count=1,.children=scopes};
    DevLabelNode *primary_children[]={&scope,&primary_id};
    DevLabelNode primary={.name="PrimaryWeapon",.shown=1,.count=2,.children=primary_children};
    DevLabelNode *inventory_children[]={&primary};
    DevLabelNode inv={.name="#inventory_panel",.shown=1,.count=1,.children=inventory_children};
    memset(roster,0,sizeof roster);
    strcpy(roster[0][0],"com_vhsK2");
    gmo_dev_inventory_names(&inv,roster[0],true);
    assert(primary_id.shown&&!strcmp(primary_id.text,"com_vhsK2")&&!scope_id.shown);
    strcpy(roster[1][0],"com_M4");
    gmo_dev_inventory_names(&inv,roster[1],true);
    assert(primary_id.shown&&!strcmp(primary_id.text,"com_M4"));
    roster[1][0][0]=0;
    gmo_dev_inventory_names(&inv,roster[1],true);
    assert(!primary_id.shown);
    gmo_dev_inventory_names(&inv,roster[0],true);
    assert(primary_id.shown);
    gmo_dev_inventory_names(&inv,roster[0],false);
    assert(!primary_id.shown);

    int tag;
    struct {void *vt;float scale;} sample={&tag,1.0f};
    gmo_dev_text_vtable=&tag;gmo_dev_scale_offset=(int)((unsigned char *)&sample.scale-(unsigned char *)&sample);
    gmo_dev_smaller(&sample);assert(sample.scale==0.72f);
    sample.scale=0.5f;gmo_dev_smaller(&sample);assert(sample.scale==0.5f);
    assert(gmo_dev_text_fit(0.72f,200,16,100,14)==0.5f);
    assert(gmo_dev_text_fit(1.0f,150,20,140,0)==140.0f/150.0f);
    assert(gmo_dev_text_fit(1.0f,90,20,140,0)==1.0f);
    assert(gmo_dev_clamp(40,-20,20)==20 && gmo_dev_clamp(-40,-20,20)==-20);
    assert(gmo_dev_text_fit(0.72f,60,16,100,14)==0.72f);
    assert(gmo_dev_compact(3)&&gmo_dev_compact(7)&&!gmo_dev_compact(0));
    char variant_id[PM_TEXT]={0};bool variant=false;
    assert(gmo_dev_slot_id(roster[0],3,variant_id,&variant)&&variant&&!strcmp(variant_id,"com_vhsK2"));
    gmo_dev_scale_offset=-1;gmo_dev_text_vtable=NULL;
    loader=saved;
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
    test_developer_item_names();
    puts("PASS: developer-mode labels, empty slots, placeholders, locked and equipped choices, panel scope, native children, trooper switching, equipment selection, and stock crowbar picker.");
    return 0;
}
