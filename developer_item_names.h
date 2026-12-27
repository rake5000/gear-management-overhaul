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

/* Text render scale is derived from the native measured text size. The
 * developer labels use unconstrained XML text dimensions so m_size holds the
 * actual laid-out width, rather than the old fixed width which did not clip. */
static const bool *gmo_dev_mode;
static int gmo_dev_scale_offset=-1,gmo_dev_text_offset=-1,gmo_dev_size_offset=-1;
static int gmo_dev_origin_offset=-1,gmo_dev_hover_offset=-1;
static int gmo_dev_image_size=-1,gmo_dev_image_scale=-1,gmo_dev_image_dirty=-1;
static int gmo_dev_template_name=-1,gmo_dev_template_string=-1;
static int64_t gmo_dev_firearm_type=-1;
static void *gmo_dev_text_vtable,*gmo_dev_image_vtable;
static void **gmo_dev_gui_manager;
static const void *(*gmo_dev_default_ammo)(const void *);
static const void *(*gmo_dev_default_scope)(const void *);

static bool gmo_dev_is_text(void *label) {
    return label && gmo_dev_text_vtable && *(void **)label==gmo_dev_text_vtable;
}
static float gmo_dev_text_fit(float cap,int w,int h,float max_w,float max_h) {
    if(max_w>0 && w>0 && max_w/w<cap)cap=max_w/w;
    if(max_h>0 && h>0 && max_h/h<cap)cap=max_h/h;
    return cap;
}
static void gmo_dev_fit_text(void *label,float cap,float max_w,float max_h) {
    if(gmo_dev_scale_offset<0 || !gmo_dev_is_text(label))return;
    if(gmo_dev_size_offset>=0){
        const int *size=(const int *)((unsigned char *)label+gmo_dev_size_offset);
        cap=gmo_dev_text_fit(cap,size[0],size[1],max_w,max_h);
    }
    *(float *)((unsigned char *)label+gmo_dev_scale_offset)=cap;
}
static void gmo_dev_smaller(void *label) {
    if(gmo_dev_scale_offset<0 || !gmo_dev_is_text(label))return;
    float *scale=(float *)((unsigned char *)label+gmo_dev_scale_offset);
    if(*scale>0.72f)*scale=0.72f;
}
static void gmo_dev_place(void *item,float x,float y) {
    if(!item || !loader->GuiSetOrigin)return;
    if(gmo_dev_origin_offset>=0){
        const float *origin=(const float *)((unsigned char *)item+gmo_dev_origin_offset);
        if(origin[0]==x && origin[1]==y)return;
    }
    loader->GuiSetOrigin(item,x,y);
}
/* Same fitting operation as the standalone picker's FitImage, but for
 * equipped cards. Native item refresh updates the texture and pixel size. */
static void gmo_dev_fit_icon(void *image,float w,float h,float max_scale) {
    if(!image || !gmo_dev_image_vtable || *(void **)image!=gmo_dev_image_vtable ||
       gmo_dev_image_size<0 || gmo_dev_image_scale<0 || gmo_dev_image_dirty<0)return;
    unsigned char *p=image;
    const float *size=(const float *)(p+gmo_dev_image_size);
    float *scale=(float *)(p+gmo_dev_image_scale);
    if(!(size[0]>0 && size[1]>0))return;
    float s=max_scale;
    if(w/size[0]<s)s=w/size[0];
    if(h/size[1]<s)s=h/size[1];
    if(scale[0]!=s || scale[1]!=s){
        scale[0]=scale[1]=s;
        *(bool *)(p+gmo_dev_image_dirty)=true;
    }
}

static void gmo_dev_show_name(void *item,bool show) {
    void *id=loader->GuiFind(item,"#id");
    if(!id)return;
    void *box=loader->GuiFind(item,"#dk2ml_ep_cell_iconbox");
    if(box){
        // All four XML templates reserve a distinct band for the ID.
        void *name=loader->GuiFind(item,"#dk2ml_ep_cell_name");
        gmo_dev_fit_text(name,0.88f,0,50);
        if(show){
            float width=gmo_dev_size_offset>=0?
                (float)*(const int *)((unsigned char *)box+gmo_dev_size_offset):0;
            gmo_dev_fit_text(id,0.72f,width>12?width-8:0,14);
        }
    }else if(show)gmo_dev_smaller(id);
    if(!!loader->GuiIsShown(id)!=show)loader->GuiShow(id,show);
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

static bool gmo_dev_compact(int slot) {
    return (slot>=1 && slot<=3) || (slot>=5 && slot<=7) || slot==9;
}
static bool gmo_dev_worn(int slot) {
    return slot==8 || slot==10 || slot>=16;
}
static bool gmo_dev_wide(int slot) {
    return slot==0 || slot==4 || slot==13 || slot==15;
}
static const char *gmo_dev_rac_widget(int slot) {
    switch(slot){
    case 0:return "#rac_pri_reserve";
    case 4:return "#rac_sec_reserve";
    case 11:return "#rac_up1_reserve";
    case 12:return "#rac_up2_reserve";
    case 13:return "#rac_sg1_reserve";
    case 14:return "#rac_sg2_reserve";
    case 15:return "#rac_sg3_reserve";
    default:return NULL;
    }
}
static bool gmo_dev_rac_shown(void *inventory,int slot) {
    const char *key=gmo_dev_rac_widget(slot);
    if(!key)return false;
    void *widget=loader->GuiFind(inventory,key);
    if(widget && loader->GuiIsShown(widget))return true;
    if(slot==0){
        widget=loader->GuiFind(inventory,"#rac_gl_reserve");
        if(widget && loader->GuiIsShown(widget))return true;
    }
    return false;
}
static void gmo_dev_inventory_layout(void *inventory,void *slot,void *label,int i) {
    if(gmo_dev_compact(i))return;
    void *name=loader->GuiFind(slot,"#name");
    void *image=loader->GuiFind(slot,"#image");
    if(gmo_dev_worn(i)){
        gmo_dev_fit_text(name,0.88f,0,50);
        gmo_dev_place(image,0,12);
        gmo_dev_fit_icon(image,124,104,0.56f);
        gmo_dev_place(label,0,-66);
    }else{
        bool rac=gmo_dev_rac_shown(inventory,i);
        bool wide=gmo_dev_wide(i);
        // RAC puts its existing controls at 30/36 native units above the
        // bottom edge. Leave that row untouched, including the UBGL widget.
        gmo_dev_place(name,0,rac?13:-54);
        gmo_dev_fit_text(name,0.86f,0,rac?40:48);
        gmo_dev_place(image,wide?0:8,rac?55:35);
        gmo_dev_fit_icon(image,wide?280:112,rac?40:76,0.50f);
        gmo_dev_place(label,0,rac?-67:-15);
    }
}

static bool gmo_dev_copy_id(const void *item,char out[PM_TEXT]) {
    if(!item || gmo_dev_template_name<0 || gmo_dev_template_string<0)return false;
    const char *id=*(const char *const *)((const unsigned char *)item+
                               gmo_dev_template_name+gmo_dev_template_string);
    if(!id || !*id)return false;
    size_t n=0;
    while(n<PM_TEXT && id[n])++n;
    if(n>=PM_TEXT)return false;
    memcpy(out,id,n+1);
    return true;
}
/* Customize_UpdateInventory uses the selected weapon's default ammo/scope
 * template when those roster entries are empty. Muzzle is a virtual control
 * showing the weapon variant's suppressedImg, not a separate equipment ID. */
static bool gmo_dev_slot_id(const void *trooper,int i,char id[PM_TEXT],bool *variant) {
    *variant=false;
    if(!trooper)return false;
    if(pm_read_static(slot_at(trooper,pm_inventory_slots[i]),string_offset,id,PM_TEXT) && *id)
        return true;
    if(!gmo_dev_compact(i) || i==9)return false;
    int parent=i<4?0:4;
    char weapon[PM_TEXT]={0};
    if(!pm_read_static(slot_at(trooper,pm_inventory_slots[parent]),string_offset,weapon,sizeof weapon)||!*weapon)return false;
    if(i-parent==3){
        memcpy(id,weapon,sizeof weapon);
        *variant=true;
        return true;
    }
    if(!object_library || !*object_library || gmo_dev_template_name<0 || gmo_dev_firearm_type<0)return false;
    const void *firearm=get_equipment(*object_library,weapon);
    if(!firearm || gmo_item_type(firearm)!=gmo_dev_firearm_type)return false;
    const void *(*lookup)(const void *)=i-parent==1?gmo_dev_default_scope:gmo_dev_default_ammo;
    return lookup && gmo_dev_copy_id(lookup((const unsigned char *)firearm+gmo_dev_template_name),id);
}
static bool gmo_dev_set_label(void *label,const char *id) {
    const char *current=NULL;
    if(gmo_dev_text_offset>=0 && gmo_dev_is_text(label))
        current=*(const char **)((unsigned char *)label+gmo_dev_text_offset);
    return (current && !strcmp(current,id)) || loader->GuiSetText(label,id)==DK2ML_OK;
}
static bool gmo_dev_is_hovered(void *slot,void *hover) {
    if(!loader->GuiParent)return hover==slot;
    // The cursor may be over a copy button or other child of the card.
    for(int n=0;hover && n<16;n++,hover=loader->GuiParent(hover)){
        if(hover==slot)return true;
        // Don't report a containing weapon/helmet when hovering its attachment.
        const char *name=loader->GuiName?loader->GuiName(hover):NULL;
        if(name)for(int j=0;j<PM_EQUIPMENT;j++)
            if(!strcmp(name,pm_slot_keys[j]))return false;
    }
    return false;
}
static void gmo_dev_inventory_names(void *inventory,const void *trooper,bool show) {
    if(!inventory)return;
    void *hover=NULL;
    if(show && gmo_dev_gui_manager && *gmo_dev_gui_manager && gmo_dev_hover_offset>=0)
        hover=*(void **)((unsigned char *)*gmo_dev_gui_manager+gmo_dev_hover_offset);
    void *readout=loader->GuiFind(inventory,"#r5k_dev_hover_name");
    char hover_text[PM_NAME]={0};
    for(int i=0;i<PM_EQUIPMENT;i++){
        void *slot=loader->GuiFind(inventory,pm_slot_keys[i]);
        if(!slot)continue;
        char label_name[64];
        snprintf(label_name,sizeof label_name,"#r5k_dev_item_%s",pm_slot_keys[i]);
        void *label=loader->GuiFind(slot,label_name);
        if(!label)continue;
        gmo_dev_inventory_layout(inventory,slot,label,i);
        char id[PM_TEXT]={0};
        bool variant=false;
        bool have=show && loader->GuiIsShown(slot) && gmo_dev_slot_id(trooper,i,id,&variant);
        if(have && hover && gmo_dev_is_hovered(slot,hover))
            snprintf(hover_text,sizeof hover_text,"%s: %s",variant?"Muzzle variant":pm_slot_keys[i],id);
        // Tiny slots cannot accommodate a readable label and icon side by side.
        // Show their complete ID in the hover readout instead.
        bool inline_id=have && !gmo_dev_compact(i);
        if(inline_id)inline_id=gmo_dev_set_label(label,id);
        if(!!loader->GuiIsShown(label)!=inline_id)loader->GuiShow(label,inline_id);
        if(inline_id)gmo_dev_fit_text(label,0.72f,gmo_dev_wide(i)?302:140,14);
    }
    if(readout){
        bool visible=*hover_text && gmo_dev_set_label(readout,hover_text);
        if(!!loader->GuiIsShown(readout)!=visible)loader->GuiShow(readout,visible);
        if(visible)gmo_dev_fit_text(readout,0.85f,620,20);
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

static int gmo_dev_field(const char *type,const char *field,size_t size) {
    int off=loader->GetFieldOffset(type,field);
    uint32_t total=loader->GetTypeSize(type);
    return off>=0 && (size_t)off+size<=total?off:-1;
}
static int gmo_dev_nested(int parent,int child) {
    return parent>=0 && child>=0?parent+child:-1;
}
static void gmo_dev_names_init(void) {
    // All native fields and globals are resolved by symbol for the live build.
    gmo_dev_mode=(const bool *)loader->ResolveSymbol("?devMode@Options@@2_NA");
    if(!gmo_dev_mode)gmo_dev_mode=(const bool *)loader->ResolveSymbol("Options::devMode");
    gmo_dev_text_vtable=loader->ResolveSymbol("??_7StaticText@GUI@@6B@");
    gmo_dev_image_vtable=loader->ResolveSymbol("??_7StaticImage@GUI@@6B@");
    int render=gmo_dev_field("GUI::StaticText","m_textRenderObject",loader->GetTypeSize("GUI::sTextRenderObject"));
    gmo_dev_scale_offset=gmo_dev_nested(render,gmo_dev_field("GUI::sTextRenderObject","scale",sizeof(float)));
    gmo_dev_text_offset=gmo_dev_field("GUI::StaticText","m_text",sizeof(const char *));
    gmo_dev_size_offset=gmo_dev_field("GUI::Item","m_size",2*sizeof(int));
    gmo_dev_origin_offset=gmo_dev_field("GUI::Item","m_localOrigin",2*sizeof(float));
    int image_render=gmo_dev_field("GUI::StaticImage","m_renderObject",loader->GetTypeSize("RenderObject2D"));
    gmo_dev_image_size=gmo_dev_nested(image_render,gmo_dev_field("RenderObject2D","size",2*sizeof(float)));
    gmo_dev_image_scale=gmo_dev_nested(image_render,gmo_dev_field("RenderObject2D","scale",2*sizeof(float)));
    gmo_dev_image_dirty=gmo_dev_nested(image_render,gmo_dev_field("RenderObject2D","bNeedsUpdate",sizeof(bool)));
    gmo_dev_gui_manager=(void **)loader->ResolveSymbol("?g_instance@GUIManager@@0PEAV1@EA");
    gmo_dev_hover_offset=gmo_dev_field("GUIManager","m_pHoverItem",sizeof(void *));
    gmo_dev_template_name=gmo_dev_field("Equipment_Template","name",loader->GetTypeSize("HashedString"));
    gmo_dev_template_string=gmo_dev_field("HashedString","m_pString",sizeof(const char *));
    if(loader->GetEnumValue("EquipmentType::eType","FIREARM",&gmo_dev_firearm_type)!=DK2ML_OK)
        gmo_dev_firearm_type=-1;
    gmo_dev_default_ammo=(const void *(*)(const void *))loader->ResolveSymbol("?GetDefaultAmmoForFirearm@EquipmentHelpers@@YAAEBVEqpAmmo_Template@@AEBVHashedString@@@Z");
    gmo_dev_default_scope=(const void *(*)(const void *))loader->ResolveSymbol("?GetDefaultScopeForFirearm@EquipmentHelpers@@YAAEBVEqpScope_Template@@AEBVHashedString@@@Z");
    if(loader->GuiChildren && loader->GuiIsShown && loader->GuiShow && loader->GuiSetText &&
       loader->Subscribe(DK2ML_EVENT_FRAME,gmo_dev_names_frame,NULL)!=DK2ML_OK)
        loader->Log("GMO: developer item names unavailable.");
}
