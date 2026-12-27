/* The stock picker already exposes developer mode through #sortid's own
 * visibility flag. GuiIsShown reads that flag even when the stock list is
 * hidden by UIe. The game's and both grids' #id labels contain the exact
 * equipment XML name; only reveal them, never modify their text or data. */
static void **gmo_dev_children(void *parent,int *count,void **stack,int capacity) {
    *count=0;
    if(!parent)return stack;
    int n=loader->GuiChildren(parent,stack,capacity);
    if(n<=0)return stack;
    if(n<=capacity){*count=n;return stack;}
    void **all=malloc((size_t)n*sizeof *all);
    if(!all)return stack;
    int got=loader->GuiChildren(parent,all,n);
    *count=got>0?(got<n?got:n):0;
    return all;
}

static const bool *gmo_dev_mode;
static int gmo_dev_scale_offset=-1,gmo_dev_text_offset=-1;
static void *gmo_dev_text_vtable;

static bool gmo_dev_is_text(void *label) {
    return label && gmo_dev_text_vtable && *(void **)label==gmo_dev_text_vtable;
}
static void gmo_dev_smaller(void *label) {
    if(gmo_dev_scale_offset<0 || !gmo_dev_is_text(label))return;
    float *scale=(float *)((unsigned char *)label+gmo_dev_scale_offset);
    // Keep the game's smaller auto-fitted scale for long labels.
    if(*scale>0.72f)*scale=0.72f;
}

static void gmo_dev_show_name(void *item,bool show) {
    void *id=loader->GuiFind(item,"#id");
    if(!id)return;
    if(!!loader->GuiIsShown(id)!=show){
        // Icon-only layouts have very little room below the icon. Move its
        // box up just in developer mode, without resizing or changing the grid.
        void *box=loader->GuiFind(item,"#dk2ml_ep_cell_iconbox");
        if(box && !loader->GuiFind(item,"#dk2ml_ep_cell_name") && loader->GuiSetOrigin)
            loader->GuiSetOrigin(box,0,show?6.0f:0.0f);
        loader->GuiShow(id,show);
    }
    if(show)gmo_dev_smaller(id);
}

static bool gmo_dev_names_sync(void *stock,void *grid) {
    void *stack[64];
    int count=0;
    bool dev=false;
    void **items=gmo_dev_children(stock,&count,stack,64);
    for(int i=0;i<count;i++){
        void *item=items[i];
        if(!item)continue;
        void *sortid=loader->GuiFind(item,"#sortid");
        if(!sortid)continue;
        bool shown=!!loader->GuiIsShown(sortid);
        dev|=shown;
        gmo_dev_show_name(item,gmo_dev_mode?*gmo_dev_mode:shown);
    }
    if(items!=stack)free(items);

    if(gmo_dev_mode)dev=*gmo_dev_mode;
    items=gmo_dev_children(grid,&count,stack,64);
    for(int i=0;i<count;i++){
        void *item=items[i];
        // Headers, the usage popup and scroll controls are not cards.
        if(item && loader->GuiFind(item,"#dk2ml_ep_cell_iconbox"))
            gmo_dev_show_name(item,dev);
    }
    if(items!=stack)free(items);
    return dev;
}

/* The inventory cards are not the picker entries: supply a separate label
 * from the same selected trooper's native inventory IDs. Never use the
 * localized label or invent an ID for an empty/implicit slot. */
static void gmo_dev_inventory_names(void *inventory,const void *trooper,bool show) {
    if(!inventory)return;
    for(int i=0;i<PM_EQUIPMENT;i++){
        void *slot=loader->GuiFind(inventory,pm_slot_keys[i]);
        if(!slot)continue;
        char label_name[64];
        snprintf(label_name,sizeof label_name,"#r5k_dev_item_%s",pm_slot_keys[i]);
        void *label=loader->GuiFind(slot,label_name);
        if(!label)continue;
        char id[PM_TEXT]={0};
        bool have=show && trooper &&
            pm_read_static(slot_at(trooper,pm_inventory_slots[i]),string_offset,id,sizeof id) && *id;
        if(have){
            const char *current=NULL;
            if(gmo_dev_text_offset>=0 && gmo_dev_is_text(label))
                current=*(const char **)((unsigned char *)label+gmo_dev_text_offset);
            if((!current || strcmp(current,id)) && loader->GuiSetText(label,id)!=DK2ML_OK)have=false;
        }
        if(!!loader->GuiIsShown(label)!=have)loader->GuiShow(label,have);
        if(have)gmo_dev_smaller(label);
    }
}

/* UIe owns its cells when installed, so update their existing label flags
 * after the normal picker has built/recycled them. No private UIe hooks or
 * new game symbols. In ordinary menus do no scanning at all. */
static void gmo_dev_names_frame(const DK2ML_Event *event,void *user) {
    (void)event;(void)user;
    static uint64_t next=0;
    static bool picker_dev=false;
    void *screen=pm_gear_screen();
    if(!screen){next=0;picker_dev=false;return;}
    uint64_t now=GetTickCount64();
    if(now<next)return;
    next=now+100;
    void *panel=loader->GuiFind(screen,"#equipment_list_panel");
    if(panel && loader->GuiIsShown(panel)){
        void *stock=loader->GuiFind(panel,"#equipment_list_parent");
        if(stock)picker_dev=gmo_dev_names_sync(stock,loader->GuiFind(panel,"#dk2ml_ep_grid"));
    }
    void *inventory=loader->GuiFind(screen,"#inventory_panel");
    if(inventory && loader->GuiIsShown(inventory))
        gmo_dev_inventory_names(inventory,pm_pointer(*pm_game_gui,pm_gui_selected),
                                gmo_dev_mode?*gmo_dev_mode:picker_dev);
}

static void gmo_dev_names_init(void) {
    // Verified static bool in the game's PDB; resolved by name for the live build.
    gmo_dev_mode=(const bool *)loader->ResolveSymbol("?devMode@Options@@2_NA");
    if(!gmo_dev_mode)gmo_dev_mode=(const bool *)loader->ResolveSymbol("Options::devMode");
    gmo_dev_text_vtable=loader->ResolveSymbol("??_7StaticText@GUI@@6B@");
    int render=loader->GetFieldOffset("GUI::StaticText","m_textRenderObject");
    int scale=loader->GetFieldOffset("GUI::sTextRenderObject","scale");
    int text=loader->GetFieldOffset("GUI::StaticText","m_text");
    uint32_t label_size=loader->GetTypeSize("GUI::StaticText");
    uint32_t render_size=loader->GetTypeSize("GUI::sTextRenderObject");
    if(render>=0 && scale>=0 && (size_t)scale+sizeof(float)<=render_size &&
       (size_t)render+render_size<=label_size)gmo_dev_scale_offset=render+scale;
    if(text>=0 && (size_t)text+sizeof(const char *)<=label_size)gmo_dev_text_offset=text;
    if(loader->GuiChildren && loader->GuiIsShown && loader->GuiShow && loader->GuiSetText &&
       loader->Subscribe(DK2ML_EVENT_FRAME,gmo_dev_names_frame,NULL)!=DK2ML_OK)
        loader->Log("GMO: developer item names unavailable.");
}
