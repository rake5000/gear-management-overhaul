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

static void gmo_dev_show_name(void *item,bool show) {
    void *id=loader->GuiFind(item,"#id");
    if(id && !!loader->GuiIsShown(id)!=show)
        loader->GuiShow(id,show);
}

static void gmo_dev_names_sync(void *stock,void *grid) {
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
        gmo_dev_show_name(item,shown);
    }
    if(items!=stack)free(items);

    items=gmo_dev_children(grid,&count,stack,64);
    for(int i=0;i<count;i++){
        void *item=items[i];
        // Headers, the usage popup and scroll controls are not cards.
        if(item && loader->GuiFind(item,"#dk2ml_ep_cell_iconbox"))
            gmo_dev_show_name(item,dev);
    }
    if(items!=stack)free(items);
}

/* UIe owns its cells when installed, so update their existing label flags
 * after the normal picker has built/recycled them. No private UIe hooks or
 * new game symbols. In ordinary menus do no scanning at all. */
static void gmo_dev_names_frame(const DK2ML_Event *event,void *user) {
    (void)event;(void)user;
    static uint64_t next=0;
    void *screen=pm_gear_screen();
    void *panel=screen?loader->GuiFind(screen,"#equipment_list_panel"):NULL;
    if(!panel||!loader->GuiIsShown(panel)){next=0;return;}
    uint64_t now=GetTickCount64();
    if(now<next)return;
    next=now+100;
    void *stock=loader->GuiFind(panel,"#equipment_list_parent");
    if(stock)gmo_dev_names_sync(stock,loader->GuiFind(panel,"#dk2ml_ep_grid"));
}
