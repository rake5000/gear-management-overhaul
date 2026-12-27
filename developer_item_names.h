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

/* Never modify an equipment image's position or scale. Measure the drawn
 * icon only to decide whether there is space for an optional ID label. */
static const bool *gmo_dev_mode;
static int gmo_dev_scale_offset=-1,gmo_dev_text_offset=-1,gmo_dev_size_offset=-1;
static int gmo_dev_origin_offset=-1,gmo_dev_global_origin=-1,gmo_dev_hover_offset=-1;
static int gmo_dev_cursor_offset=-1,gmo_dev_gui_width=-1,gmo_dev_gui_height=-1;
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
static int gmo_dev_dimension(const void *item,int axis) {
    if(!item || gmo_dev_size_offset<0)return 0;
    return ((const int *)((const unsigned char *)item+gmo_dev_size_offset))[axis];
}
static float gmo_dev_fit_text(void *label,float cap,float max_w,float max_h) {
    if(gmo_dev_scale_offset<0 || !gmo_dev_is_text(label))return cap;
    cap=gmo_dev_text_fit(cap,gmo_dev_dimension(label,0),gmo_dev_dimension(label,1),max_w,max_h);
    float *scale=(float *)((unsigned char *)label+gmo_dev_scale_offset);
    if(*scale!=cap)*scale=cap;
    return cap;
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
static bool gmo_dev_icon_bottom(void *image,void *box,float *bottom) {
    // No visible icon has no collision.
    if(!image || !loader->GuiIsShown(image)){*bottom=1000;return true;}
    if(!gmo_dev_image_vtable || *(void **)image!=gmo_dev_image_vtable ||
       gmo_dev_image_size<0 || gmo_dev_image_scale<0 || gmo_dev_origin_offset<0)return false;
    const unsigned char *p=image;
    const float *size=(const float *)(p+gmo_dev_image_size);
    const float *scale=(const float *)(p+gmo_dev_image_scale);
    const float *origin=(const float *)(p+gmo_dev_origin_offset);
    if(!(size[1]>=0 && scale[1]>=0))return false;
    *bottom=origin[1]-size[1]*scale[1]*0.5f;
    if(box)*bottom+=((const float *)((const unsigned char *)box+gmo_dev_origin_offset))[1];
    return true;
}
static bool gmo_dev_set_label(void *label,const char *id);
/* Two fixed XML ID positions are available in named picker cards.
 * Only their visibility changes; never move a loaded card or its labels. */
static int gmo_dev_grid_area(void *item,void *box) {
    void *name=loader->GuiFind(item,"#dk2ml_ep_cell_name");
    void *image=loader->GuiFind(box,"#dk2ml_ep_cell_img");
    int width=gmo_dev_dimension(box,0);
    if(width<=0)return 1;
    float icon_bottom;
    if(!gmo_dev_icon_bottom(image,box,&icon_bottom))return 0;
    if(name){
        float name_top=width>200?-13.0f:-14.0f;
        int name_h=gmo_dev_dimension(name,1);
        if(icon_bottom>=name_top+16)return 1;
        if(name_h>0 && name_top-name_h>=-53)return 2;
        return 0;
    }
    return icon_bottom>=(width>150?-33.0f:-21.0f)+8?1:0;
}
static void gmo_dev_set_shown(void *item,bool shown) {
    if(item && !!loader->GuiIsShown(item)!=shown)loader->GuiShow(item,shown);
}
static void gmo_dev_show_name(void *item,bool show) {
    void *id=loader->GuiFind(item,"#id");
    if(!id)return;
    void *box=loader->GuiFind(item,"#dk2ml_ep_cell_iconbox");
    if(!box){
        if(show)gmo_dev_smaller(id);
        gmo_dev_set_shown(id,show);
        return;
    }
    void *bottom=loader->GuiFind(item,"#r5k_dev_picker_bottom");
    int area=show?gmo_dev_grid_area(item,box):0;
    float width=(float)gmo_dev_dimension(box,0);
    if(area==1 && gmo_dev_fit_text(id,0.72f,width>8?width-8:0,13)<0.50f)area=0;
    if(area==2){
        const char *text=gmo_dev_text_offset>=0 && gmo_dev_is_text(id)?
            *(const char **)((unsigned char *)id+gmo_dev_text_offset):NULL;
        if(!bottom || !text || !*text || !gmo_dev_set_label(bottom,text) ||
           gmo_dev_fit_text(bottom,0.72f,width>8?width-8:0,13)<0.50f)area=0;
    }
    gmo_dev_set_shown(id,area==1);
    gmo_dev_set_shown(bottom,area==2);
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
    if(!widget)widget=loader->GuiFind(NULL,key);
    if(widget && loader->GuiIsShown(widget))return true;
    if(slot==0){
        widget=loader->GuiFind(inventory,"#rac_gl_reserve");
        if(!widget)widget=loader->GuiFind(NULL,"#rac_gl_reserve");
        if(widget && loader->GuiIsShown(widget))return true;
    }
    return false;
}
/* The layout and the regular names are pure XML. The fixed optional ID
 * areas are selected by visibility only; use the tooltip if crowded. */
static bool gmo_dev_inventory_inline(void *slot,void *label,int i,bool rac) {
    if(gmo_dev_compact(i))return false;
    float y=gmo_dev_worn(i)?-73:-47;
    float width=gmo_dev_wide(i)?302:140;
    if(rac){
        if(!gmo_dev_wide(i))return false;
        y=-36;
        width=(i==0 || i==4)?142:98;
    }
    float icon_bottom;
    if(gmo_dev_icon_bottom(loader->GuiFind(slot,"#image"),NULL,&icon_bottom) &&
       icon_bottom<y+8)return false;
    return gmo_dev_fit_text(label,0.72f,width,13)>=0.50f;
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
static void gmo_dev_inventory_names(void *inventory,const void *trooper,bool show) {
    if(!inventory)return;
    for(int i=0;i<PM_EQUIPMENT;i++){
        void *slot=loader->GuiFind(inventory,pm_slot_keys[i]);
        if(!slot)continue;
        char label_name[64];
        snprintf(label_name,sizeof label_name,"#r5k_dev_item_%s",pm_slot_keys[i]);
        void *label=loader->GuiFind(slot,label_name);
        if(!label)continue;
        char alt_name[64];
        snprintf(alt_name,sizeof alt_name,"#r5k_dev_rac_%s",pm_slot_keys[i]);
        void *alt=loader->GuiFind(slot,alt_name);
        char id[PM_TEXT]={0};
        bool variant=false;
        bool have=show && loader->GuiIsShown(slot) && gmo_dev_slot_id(trooper,i,id,&variant);
        bool rac=have && gmo_dev_rac_shown(inventory,i);
        bool inline_id=have && !gmo_dev_compact(i);
        if(rac && i==0){
            void *gl=loader->GuiFind(NULL,"#rac_gl_reserve");
            if(gl && loader->GuiIsShown(gl))inline_id=false;
        }
        void *visible_label=rac?alt:label;
        if(inline_id)inline_id=visible_label && gmo_dev_set_label(visible_label,id) &&
                                  gmo_dev_inventory_inline(slot,visible_label,i,rac);
        gmo_dev_set_shown(label,inline_id && !rac);
        gmo_dev_set_shown(alt,inline_id && rac);
    }
}

/* Native GUI manager's hover target is authoritative, so slot actions and
 * the picker still behave normally. Search direct children for the picker's
 * exact #id instead of accidentally selecting the first item in a grid. */
static void *gmo_dev_direct_child(void *parent,const char *name) {
    if(!loader->GuiName)return NULL;
    void *stack[64];int n=0;
    void **items=gmo_dev_children(parent,&n,stack,64);
    void *result=NULL;
    for(int i=0;i<n;i++){
        const char *key=items[i]?loader->GuiName(items[i]):NULL;
        if(key && !strcmp(key,name)){result=items[i];break;}
    }
    if(items!=stack)free(items);
    return result;
}
static bool gmo_dev_hover_text(void *hover,void *screen,const void *trooper,char out[PM_NAME]) {
    if(!loader->GuiName || !loader->GuiParent)return false;
    for(int depth=0;hover && hover!=screen && depth<16;depth++,hover=loader->GuiParent(hover)){
        const char *key=loader->GuiName(hover);
        if(key)for(int i=0;i<PM_EQUIPMENT;i++)if(!strcmp(key,pm_slot_keys[i])){
            char id[PM_TEXT]={0};bool variant=false;
            if(!gmo_dev_slot_id(trooper,i,id,&variant))return false;
            snprintf(out,PM_NAME,"%s: %s",variant?"Muzzle variant":key,id);
            return true;
        }
        void *id=gmo_dev_direct_child(hover,"#id");
        if(id && gmo_dev_text_offset>=0 && gmo_dev_is_text(id)){
            const char *text=*(const char **)((unsigned char *)id+gmo_dev_text_offset);
            if(text && *text){snprintf(out,PM_NAME,"%s",text);return true;}
        }
    }
    return false;
}
static float gmo_dev_clamp(float x,float low,float high) {
    return x<low?low:x>high?high:x;
}
static void gmo_dev_tooltip(void *screen,const void *trooper,bool show) {
    void *root=loader->GuiFind(screen,"#r5k_dev_hover_tooltip");
    if(!root)return;
    void *label=loader->GuiFind(root,"#r5k_dev_hover_name");
    char text[PM_NAME]={0};
    unsigned char *gui=gmo_dev_gui_manager?*gmo_dev_gui_manager:NULL;
    bool visible=show && gui && gmo_dev_cursor_offset>=0 && gmo_dev_hover_offset>=0 &&
                  label && gmo_dev_hover_text(*(void **)(gui+gmo_dev_hover_offset),screen,trooper,text);
    if(visible)visible=gmo_dev_set_label(label,text);
    if(visible){
        float s=gmo_dev_fit_text(label,0.85f,560,22);
        float w=gmo_dev_dimension(label,0)*s+22;
        float h=32;
        if(w<32)w=32;
        // Only the tooltip background is resized; equipment images are read-only.
        if(gmo_dev_image_vtable && *(void **)root==gmo_dev_image_vtable &&
           gmo_dev_image_size>=0 && gmo_dev_image_dirty>=0){
            float *size=(float *)((unsigned char *)root+gmo_dev_image_size);
            if(size[0]!=w || size[1]!=h){
                size[0]=w;size[1]=h;
                *(bool *)((unsigned char *)root+gmo_dev_image_dirty)=true;
            }
        }
        const float *cursor=(const float *)(gui+gmo_dev_cursor_offset);
        float half_w=gmo_dev_gui_width>=0?*(int *)(gui+gmo_dev_gui_width)*0.5f:1280;
        float half_h=gmo_dev_gui_height>=0?*(int *)(gui+gmo_dev_gui_height)*0.5f:720;
        if(half_w<400)half_w=1280;
        if(half_h<200)half_h=720;
        float x=cursor[0]+w*0.5f+16;
        float y=cursor[1]-h*0.5f-18;
        if(x+w*0.5f>half_w)x=cursor[0]-w*0.5f-16;
        if(y-h*0.5f< -half_h)y=cursor[1]+h*0.5f+18;
        x=gmo_dev_clamp(x,-half_w+w*0.5f,half_w-w*0.5f);
        y=gmo_dev_clamp(y,-half_h+h*0.5f,half_h-h*0.5f);
        if(gmo_dev_global_origin>=0){
            const float *origin=(const float *)((unsigned char *)screen+gmo_dev_global_origin);
            x-=origin[0];y-=origin[1];
        }
        gmo_dev_place(root,x,y);
    }
    if(!!loader->GuiIsShown(root)!=visible)loader->GuiShow(root,visible);
}

/* Update the cursor tooltip every frame and refresh the card labels only
 * at the original 100 ms interval. Nothing is changed outside the gear UI. */
static void gmo_dev_names_frame(const DK2ML_Event *event,void *user) {
    (void)event;(void)user;
    static uint64_t next=0;
    static bool picker_dev=false;
    void *screen=pm_gear_screen();
    if(!screen){next=0;picker_dev=false;return;}
    uint64_t now=GetTickCount64();
    const void *trooper=pm_pointer(*pm_game_gui,pm_gui_selected);
    if(now>=next){
        next=now+100;
        void *panel=loader->GuiFind(screen,"#equipment_list_panel");
        if(panel && loader->GuiIsShown(panel)){
            void *stock=loader->GuiFind(panel,"#equipment_list_parent");
            if(stock)picker_dev=gmo_dev_names_sync(stock,loader->GuiFind(panel,"#dk2ml_ep_grid"));
        }
        void *inventory=loader->GuiFind(screen,"#inventory_panel");
        if(inventory && loader->GuiIsShown(inventory))
            gmo_dev_inventory_names(inventory,trooper,gmo_dev_mode?*gmo_dev_mode:picker_dev);
    }
    gmo_dev_tooltip(screen,trooper,gmo_dev_mode?*gmo_dev_mode:picker_dev);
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
    gmo_dev_global_origin=gmo_dev_field("GUI::Item","m_origin",2*sizeof(float));
    int image_render=gmo_dev_field("GUI::StaticImage","m_renderObject",loader->GetTypeSize("RenderObject2D"));
    gmo_dev_image_size=gmo_dev_nested(image_render,gmo_dev_field("RenderObject2D","size",2*sizeof(float)));
    gmo_dev_image_scale=gmo_dev_nested(image_render,gmo_dev_field("RenderObject2D","scale",2*sizeof(float)));
    gmo_dev_image_dirty=gmo_dev_nested(image_render,gmo_dev_field("RenderObject2D","bNeedsUpdate",sizeof(bool)));
    gmo_dev_gui_manager=(void **)loader->ResolveSymbol("g_pGUIManager");
    if(!gmo_dev_gui_manager)gmo_dev_gui_manager=(void **)loader->ResolveSymbol("?g_instance@GUIManager@@0PEAV1@EA");
    gmo_dev_hover_offset=gmo_dev_field("GUIManager","m_pHoverItem",sizeof(void *));
    gmo_dev_cursor_offset=gmo_dev_field("GUIManager","m_cursor",2*sizeof(float));
    gmo_dev_gui_width=gmo_dev_field("GUIManager","m_width",sizeof(int));
    gmo_dev_gui_height=gmo_dev_field("GUIManager","m_height",sizeof(int));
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
