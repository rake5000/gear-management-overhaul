#ifndef R5K_PRESETS_RUNTIME_H
#define R5K_PRESETS_RUNTIME_H
#include "preset_store.h"
typedef struct {float x,y;} PM_Vec2;
typedef struct {PM_Preset preset; wchar_t file[MAX_PATH];} PM_Entry;
static PM_Entry pm_library[PM_LIBRARY];
static PM_Preset pm_work;
static PM_Context pm_context;
static PM_Plan pm_mapping;
static int pm_library_count,pm_selected=-1,pm_kind=PM_TROOPER,pm_scope;
static bool pm_open,pm_captured,pm_include_portraits;
static void sc_frame(void);
static bool pm_library_loaded,pm_reload_pending;
static unsigned pm_reload_wait;
static char pm_name[PM_NAME],pm_status[256];
static wchar_t pm_root[MAX_PATH],pm_selected_file[MAX_PATH];
static const wchar_t *pm_folders[]={L"",L"trooper",L"section",L"unit"};
static int pm_inventory_slots[PM_EQUIPMENT];
static int pm_gui_selected,pm_gui_screen,pm_squad_roster,pm_squad_count,pm_squad_unit,pm_squad_name,pm_class_offset;
static int pm_window_flags,pm_click_event;
static void **pm_game_gui,**pm_gui_manager,**pm_imgui_context;
static int pm_imgui_io, pm_imgui_mouse_capture, pm_imgui_keyboard_capture;
static int pm_imgui_text_input, pm_gui_focused_item;
static bool pm_copy_down, pm_paste_down, pm_hotkeys_focused;
static const void *(*pm_get_squad)(const void *);
static void (*pm_roster_save)(void);
static void (*pm_update_inventory)(void *,void *);
static void (*pm_update_stats)(void *,const void *,bool,void *);
static bool (*pm_begin)(const char *,bool *,int);
static void (*pm_end)(void),(*pm_text)(const char *,...),(*pm_same_line)(float,float),(*pm_end_child)(void);
static bool (*pm_button_fn)(const char *,const PM_Vec2 *);
static bool (*pm_checkbox)(const char *,bool *);
static void pg_capture_path(const void *trooper,char *path);
static bool pg_apply_path(void *trooper,const char *path,uint32_t unit,uint32_t class_id);
static void pg_refresh(void *trooper);
static bool (*pm_input)(const char *,const char *,char *,int,const PM_Vec2 *,int,void *,void *);
static bool (*pm_selectable)(const char *,bool,int,const PM_Vec2 *);
static bool (*pm_begin_child)(const char *,unsigned,const PM_Vec2 *,bool,int);
static unsigned char *pm_live_roster;
static void *pm_live_selected;
static const void *pm_live_squad;
static bool pm_button(const char *label) {
    const PM_Vec2 size={0,0};
    return pm_button_fn && pm_button_fn(label,&size);
}
static bool pm_bind_button(void) {
    pm_button_fn=(bool (*)(const char *,const PM_Vec2 *))gmo_require_symbol("ImGui::Button");
    return pm_button_fn!=NULL;
}
static void *pm_pointer(const void *p,int off) {void *v;memcpy(&v,(const unsigned char *)p+off,sizeof v);return v;}
static bool pm_read_static(const void *p,int off,char *out,size_t capacity) {
    const char *text=(const char *)p+off;
    const char *end=memchr(text,0,capacity);
    if(!end)return false;
    memcpy(out,text,(size_t)(end-text)+1);return true;
}
static void *pm_gear_screen(void) {
    if (!layout_active || !pm_game_gui || !*pm_game_gui) return NULL;
    void *screen = pm_pointer(*pm_game_gui, pm_gui_screen);
    return screen && loader->GuiIsShown(screen) ? screen : NULL;
}
static const unsigned char *pm_current_io(void) {
    if (!pm_imgui_context || !*pm_imgui_context) return NULL;
    return (const unsigned char *)*pm_imgui_context + pm_imgui_io;
}
static bool pm_wants_input(void) {
    const unsigned char *io = pm_current_io();
    return io && (io[pm_imgui_mouse_capture] || io[pm_imgui_keyboard_capture]);
}
static bool pm_get_context(void) {
    if (!pm_gear_screen()) return false;
    void *gui = *pm_game_gui;
    pm_live_selected=pm_pointer(gui,pm_gui_selected);
    if(!pm_live_selected || !(pm_live_squad=pm_get_squad(pm_live_selected))) return false;
    int count;memcpy(&count,(const unsigned char *)pm_live_squad+pm_squad_count,sizeof count);
    if(count<1 || count>PM_MEMBERS) return false;
    pm_live_roster=(unsigned char *)(uintptr_t)pm_live_squad+pm_squad_roster;
    memset(&pm_context,0,sizeof pm_context);pm_context.count=count;pm_context.selected=-1;
    if(!pm_read_static(pm_live_squad,pm_squad_unit+string_offset,pm_context.unit,PM_TEXT))return false;
    for(int i=0;i<count;++i) {
        unsigned char *trooper=pm_live_roster+(size_t)i*trooper_size;
        if(trooper==pm_live_selected)pm_context.selected=i;
        if(!pm_read_static(trooper,pm_class_offset+string_offset,pm_context.classes[i],PM_TEXT))return false;
    }
    return pm_context_build(&pm_context);
}
static bool pm_storage_ready(void) {
    if(pm_root[0])return true;
    const wchar_t *config=loader->GetConfigDir();
    if(!config || wcslen(config)>=MAX_PATH)return false;
    wchar_t root[MAX_PATH];wcscpy(root,config);
    for(wchar_t *p=root;*p;++p)if(*p==L'/')*p=L'\\';
    wchar_t *marker=wcsstr(root,L"\\dk2ml\\");
    if(!marker)return false;
    *marker=0;
    if(wcslen(root)+wcslen(L"\\loadout_presets\\section")>=MAX_PATH)return false;
    wcscat(root,L"\\loadout_presets");
    if(!CreateDirectoryW(root,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    for(int k=1;k<=3;++k) {
        wchar_t folder[MAX_PATH];swprintf(folder,MAX_PATH,L"%ls\\%ls",root,pm_folders[k]);
        if(!CreateDirectoryW(folder,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    }
    wcscpy(pm_root,root);return true;
}
static int pm_compare_entries(const void *a,const void *b) {
    return _stricmp(((const PM_Entry *)a)->preset.name,((const PM_Entry *)b)->preset.name);
}
static void pm_reload(void) {
    ULONGLONG started=GetTickCount64();
    pm_reload_pending=false;pm_status[0]=0;
    pm_selected=-1;pm_library_count=0;
    if(!pm_storage_ready()) {strcpy(pm_status,"Could not open the loadout_presets folder beside your roster.");return;}
    int ignored=0;
    for(int k=1;k<=3;++k) {
        wchar_t pattern[MAX_PATH];swprintf(pattern,MAX_PATH,L"%ls\\%ls\\*.ini",pm_root,pm_folders[k]);
        WIN32_FIND_DATAW data;HANDLE search=FindFirstFileW(pattern,&data);
        if(search==INVALID_HANDLE_VALUE)continue;
        do {
            if(data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))continue;
            if(pm_library_count>=PM_LIBRARY) {++ignored;continue;}
            PM_Entry *entry=&pm_library[pm_library_count];
            if(wcslen(pm_root)+wcslen(pm_folders[k])+wcslen(data.cFileName)+3>=MAX_PATH) {++ignored;continue;}
            swprintf(entry->file,MAX_PATH,L"%ls\\%ls\\%ls",pm_root,pm_folders[k],data.cFileName);
            if(pm_read_preset(entry->file,&entry->preset) && entry->preset.kind==k)++pm_library_count;
            else ++ignored;
        } while(FindNextFileW(search,&data));
        FindClose(search);
    }
    qsort(pm_library,(size_t)pm_library_count,sizeof pm_library[0],pm_compare_entries);
    for(int i=0;i<pm_library_count;++i)if(!wcscmp(pm_selected_file,pm_library[i].file))pm_selected=i;
    if(ignored)snprintf(pm_status,sizeof pm_status,"Skipped %d invalid, unsupported, or excess preset files.",ignored);
    pm_library_loaded=true;
    loader->Log("Preset library: %d entries loaded in %llu ms.",pm_library_count,(unsigned long long)(GetTickCount64()-started));
}
static void pm_request_library(void){
    if(!pm_library_loaded){pm_reload_pending=true;pm_reload_wait=1;strcpy(pm_status,"Loading preset library...");}
}
static bool pm_load_due(void){
    if(!pm_reload_pending)return false;
    if(pm_reload_wait){--pm_reload_wait;return false;}
    pm_reload_pending=false;return true;
}
static bool pm_capture(PM_Preset *p) {
    memset(p,0,sizeof *p);p->kind=pm_kind;
    strcpy(p->unit,pm_context.unit);strcpy(p->name,pm_name);
    int first=pm_kind==PM_UNIT?0:pm_context.selected_section;
    int last=pm_kind==PM_UNIT?pm_context.section_count:first+1;
    for(int s=first;s<last;++s) {
        PM_Section *out=&p->sections[p->section_count++];
        strcpy(out->class_id,pm_context.sections[s].class_id);
        out->count=pm_kind==PM_TROOPER?1:pm_context.sections[s].count;
        for(int i=0;i<out->count;++i) {
            int index=pm_kind==PM_TROOPER?pm_context.selected:pm_context.indices[s][i];
            const void *trooper=pm_live_roster+(size_t)index*trooper_size;
            PM_Member *member=&p->members[p->member_count++];strcpy(member->class_id,pm_context.classes[index]);
            for(int g=0;g<PM_EQUIPMENT;++g)if(!pm_read_static(slot_at(trooper,pm_inventory_slots[g]),string_offset,member->gear[g],PM_TEXT))return false;
            for(int r=0;r<PM_RAC_SLOTS;r++){
                int g=pm_rac_slots[r];
                if(member->gear[g][0])member->rac[r]=gmo_rac_capture(trooper,pm_inventory_slots[g]);
            }
            if(pm_include_portraits)pg_capture_path(trooper,member->portrait);
        }
    }
    return pm_valid(p);
}
static void pm_trim_name(void) {
    size_t length=strlen(pm_name);
    while(length && (pm_name[length-1]==' ' || pm_name[length-1]=='\t'))pm_name[--length]=0;
    char *start=pm_name;while(*start==' ' || *start=='\t')++start;
    if(start!=pm_name)memmove(pm_name,start,strlen(start)+1);
}
static bool pm_save_name_matches(int index) {
    const PM_Preset *p=&pm_library[index].preset;
    wchar_t a[PM_NAME],b[PM_NAME];PM_Plan plan;
    return p->kind==pm_kind && pm_wide(p->name,a,PM_NAME) && pm_wide(pm_name,b,PM_NAME) &&
           CompareStringOrdinal(a,-1,b,-1,TRUE)==CSTR_EQUAL && pm_plan(p,&pm_context,0,&plan);
}
// Re-saving with an absent/older RAC must not erase saved optional
// counts for the same member and exact item. A changed item does not
// inherit the previous item's count.
static void pm_preserve_rac(PM_Preset *updated,const PM_Preset *old){
    if(updated->member_count!=old->member_count||updated->kind!=old->kind||strcmp(updated->unit,old->unit))return;
    for(int m=0;m<updated->member_count;m++){
        PM_Member *to=&updated->members[m];const PM_Member *from=&old->members[m];
        if(!pm_same_role(updated->unit,to->class_id,from->class_id))continue;
        for(int r=0;r<PM_RAC_SLOTS;r++){
            int g=pm_rac_slots[r];
            if(!to->gear[g][0]||strcmp(to->gear[g],from->gear[g]))continue;
            if(!to->rac[r].have_count&&from->rac[r].have_count){
                to->rac[r].have_count=true;to->rac[r].count=from->rac[r].count;
            }
            if(!to->rac[r].have_secondary&&from->rac[r].have_secondary){
                to->rac[r].have_secondary=true;to->rac[r].secondary=from->rac[r].secondary;
            }
        }
    }
}
static void pm_save_current(void) {
    pm_trim_name();
    if(!pm_text_valid(pm_name,sizeof pm_name,false)) {strcpy(pm_status,"Enter a name without quotes or line breaks.");return;}
    if(!pm_storage_ready() || !pm_capture(&pm_work)) {strcpy(pm_status,"Could not capture this loadout.");return;}
    int existing=-1;
    for(int i=0;i<pm_library_count;++i)if(pm_save_name_matches(i)) {existing=i;if(i==pm_selected)break;}
    if(existing>=0)pm_preserve_rac(&pm_work,&pm_library[existing].preset);
    if(existing<0 && pm_library_count>=PM_LIBRARY) {strcpy(pm_status,"The library holds 128 presets. Delete one before saving another.");return;}
    FILETIME now;GetSystemTimeAsFileTime(&now);ULARGE_INTEGER time;time.LowPart=now.dwLowDateTime;time.HighPart=now.dwHighDateTime;
    static unsigned counter;
    if(wcslen(pm_root)+wcslen(pm_folders[pm_kind])+50>=MAX_PATH) {strcpy(pm_status,"The preset folder path is too long.");return;}
    wchar_t file[MAX_PATH];
    if(existing>=0)wcscpy(file,pm_library[existing].file);
    else swprintf(file,MAX_PATH,L"%ls\\%ls\\%016llx-%08lx-%08x.ini",pm_root,pm_folders[pm_kind],(unsigned long long)time.QuadPart,(unsigned long)GetCurrentProcessId(),++counter);
    if(!pm_write_preset(file,&pm_work)) {strcpy(pm_status,"Could not save the preset file.");return;}
    // Retire duplicate names made by the earlier save-new behavior, within the
    // same visible compatibility group only, after the replacement is durable.
    unsigned duplicates_failed=0;
    for(int i=0;i<pm_library_count;++i)if(i!=existing && pm_save_name_matches(i) && !DeleteFileW(pm_library[i].file))++duplicates_failed;
    wcscpy(pm_selected_file,file);pm_reload();
    snprintf(pm_status,sizeof pm_status,"%s '%s' (%d trooper%s).",existing>=0?"Updated":"Saved",pm_work.name,pm_work.member_count,pm_work.member_count==1?"":"s");
    if(duplicates_failed)strcpy(pm_status,"Preset saved; an older duplicate could not be removed.");
}
static void pm_delete_selected(void) {
    if(pm_selected<0 || pm_selected>=pm_library_count)return;
    if(DeleteFileW(pm_library[pm_selected].file)) {pm_selected_file[0]=0;pm_reload();strcpy(pm_status,"Preset deleted.");}
    else strcpy(pm_status,"Could not delete the preset.");
}
static void pm_apply_with_locks(const char *lock_file) {
    if(!object_library || !*object_library) {strcpy(pm_status,"Equipment definitions are not available yet.");return;}
    if(pm_selected<0 || !pm_get_context() || !pm_plan(&pm_library[pm_selected].preset,&pm_context,pm_scope,&pm_mapping)) {
        strcpy(pm_status,"This preset no longer matches the selected trooper or unit.");return;
    }
    const PM_Preset *p=&pm_library[pm_selected].preset;
    unsigned missing=0,missing_portraits=0, locked_slots=0, blocked_nvg=0,rac_failed=0;
    bool managed[PM_MEMBERS]={0};
    // The old RAC preset-hash lookup can affect other members of the
    // current roster from a single Roster::Save. Suppress it throughout
    // the managed load, including old presets without count keys.
    if(gmo_rac)for(int i=0;i<pm_context.count;i++){
        void *trooper=pm_live_roster+(size_t)i*trooper_size;
        managed[i]=gmo_rac->BeginManagedPaste(trooper);
    }
    bool portrait_applied[PM_MEMBERS]={0};
    const uint32_t portrait_unit=pm_hash(pm_context.unit);
    // Unit/class filtering has already passed. As requested, leave gear restrictions
    // to the game: restore all known item IDs directly, changing portraits only if saved and eligible.
    for(int i=0;i<pm_mapping.count;++i) {
        unsigned char *target=pm_live_roster+(size_t)pm_mapping.target[i]*trooper_size;
        const PM_Member *member=&p->members[pm_mapping.source[i]];
        const uint64_t locked = el_trooper_locks(lock_file, target);
        uint32_t accepted=0;
        for(int g=0;g<PM_EQUIPMENT;++g) {
            const char *item=member->gear[g];
            const char *before = (const char *)slot_at(target, pm_inventory_slots[g]) + string_offset;
            char previous[PM_TEXT];
            if (paste_diagnostics) {
                memcpy(previous, before, sizeof previous - 1);
                previous[sizeof previous - 1] = 0;
            }
            if (el_is_locked(locked, pm_inventory_slots[g])) {
                const char *current = (const char *)slot_at(target, pm_inventory_slots[g]) + string_offset;
                const int rac_index=pm_rac_index(g);
                const bool saved_count=gmo_rac&&rac_index>=0&&
                    (member->rac[rac_index].have_count||member->rac[rac_index].have_secondary);
                if (strncmp(current, item, PM_TEXT)||saved_count) ++locked_slots;
                if (paste_diagnostics) diag_slot("preset", target, pm_inventory_slots[g], previous, item,
                    strncmp(current, item, PM_TEXT) ? "locked" : "already matched");
                continue;
            }
            if (nvg_ready && pm_inventory_slots[g] == nvg_slot && nvg_is_equipped(item) &&
                !nvg_helmet_allows(target)) {
                ++blocked_nvg;
                if (paste_diagnostics) diag_slot("preset", target, pm_inventory_slots[g], previous, item,
                    "headgear does not accept NVGs");
                continue;
            }
            if(*item && (!*object_library || !get_equipment(*object_library,item))) {
                ++missing;
                if (paste_diagnostics) diag_slot("preset", target, pm_inventory_slots[g], previous, item,
                    "equipment definition unavailable");
                continue;
            }
            unsigned char *destination=target+inventory_offset+(size_t)pm_inventory_slots[g]*string_size;
            memset(destination,0,string_size);strcpy((char *)destination+string_offset,item);
            uint32_t hash=pm_hash(item);memcpy(destination+hash_offset,&hash,sizeof hash);
            accepted|=UINT32_C(1)<<g;
            if (paste_diagnostics) diag_slot("preset", target, pm_inventory_slots[g], previous, item,
                strcmp(previous, item) ? "applied" : "already matched");
        }
        nvg_clear_unsupported(target, locked);
        // Equipment equality is irrelevant: only accepted, unlocked slots
        // can receive their recorded counts, including count-only changes.
        if(gmo_rac)for(int r=0;r<PM_RAC_SLOTS;r++){
            int g=pm_rac_slots[r];
            if(!(accepted&(UINT32_C(1)<<g))||!member->gear[g][0]||
               (!member->rac[r].have_count&&!member->rac[r].have_secondary))continue;
            int slot=pm_inventory_slots[g];
            if(managed[pm_mapping.target[i]]){
                GMO_RacResult result=gmo_rac_apply(target,slot,member->gear[g],member->rac[r]);
                rac_failed+=result.failed;
            }else if(gmo_rac_needs_count(target,slot,member->rac[r]))++rac_failed;
        }
        if(member->portrait[0]) {
            portrait_applied[i]=pg_apply_path(target,member->portrait,portrait_unit,pm_hash(pm_context.classes[pm_mapping.target[i]]));
            if(!portrait_applied[i])++missing_portraits;
        }
    }
    pm_roster_save();
    for(int i=0;i<pm_context.count;i++)if(managed[i])
        gmo_rac->EndManagedPaste(pm_live_roster+(size_t)i*trooper_size);
    void *screen=pm_pointer(*pm_game_gui,pm_gui_screen);
    void *inventory=loader->GuiFind(screen,"#inventory_panel");
    pm_update_inventory(pm_live_selected,inventory);
    pm_update_stats(pm_live_selected,pm_live_squad,false,screen);
    for(int i=0;i<pm_mapping.count;++i)if(portrait_applied[i])
        pg_refresh(pm_live_roster+(size_t)pm_mapping.target[i]*trooper_size);
    snprintf(pm_status,sizeof pm_status,"Applied to %d trooper%s. %u missing item%s kept unchanged.",pm_mapping.count,pm_mapping.count==1?"":"s",missing,missing==1?"":"s");
    if (locked_slots) {
        size_t used = strlen(pm_status);
        snprintf(pm_status + used, sizeof pm_status - used, " %u locked slot%s kept unchanged.",
                 locked_slots, locked_slots == 1 ? "" : "s");
    }
    if (blocked_nvg) {
        size_t used = strlen(pm_status);
        snprintf(pm_status + used, sizeof pm_status - used, " NVGs skipped for %u incompatible headgear slot%s.",
                 blocked_nvg, blocked_nvg == 1 ? "" : "s");
    }
    if(missing_portraits) {
        size_t used=strlen(pm_status);
        snprintf(pm_status+used,sizeof pm_status-used," %u unavailable portrait%s kept unchanged.",missing_portraits,missing_portraits==1?"":"s");
    }
    if(rac_failed){
        size_t used=strlen(pm_status);
        snprintf(pm_status+used,sizeof pm_status-used," %u RAC slot count(s) could not be applied.",rac_failed);
    }
    loader->Log("Preset '%s' applied to %d troopers; %u missing items retained.",p->name,pm_mapping.count,missing);
}
static void pm_apply(void){
    char *lock_file=el_read_locks();
    pm_apply_with_locks(lock_file);
    free(lock_file);
}
static void pm_capture_input(bool active) {
    bool capture=active;
    if(capture!=pm_captured && loader->CaptureGameInput(capture?1:0)==DK2ML_OK)pm_captured=capture;
}
static int pm_gui_input_pre(DK2ML_Regs *regs,void *user) {
    (void)user;
    if(pm_captured && layout_active && pm_gui_manager && *pm_gui_manager==(void *)(uintptr_t)DK2ML_Arg(regs,0)) {
        // GUIManager::UpdateInput returns whether input was consumed. Protect text
        // entry (including spaces/Escape) and clicks from reaching the gear screen.
        regs->rax=1;return DK2ML_SKIP_ORIGINAL;
    }
    return DK2ML_CALL_ORIGINAL;
}
static bool pm_editing_text(void *screen) {
    const unsigned char *io = pm_current_io();
    if (io && io[pm_imgui_text_input]) return true;
    if (!pm_gui_manager || !*pm_gui_manager) return false;
    void *focused = pm_pointer(*pm_gui_manager, pm_gui_focused_item);
    return focused && (focused == loader->GuiFind(screen, "#trooper_name") ||
                       focused == loader->GuiFind(screen, "#dk2ml_lo_rename_box"));
}

static void pm_loadout_shortcuts(bool copy_down, bool paste_down, bool ctrl_only) {
    const bool copy_pressed = copy_down && !pm_copy_down;
    const bool paste_pressed = paste_down && !pm_paste_down;
    pm_copy_down = copy_down;
    pm_paste_down = paste_down;
    if (!ctrl_only || (!copy_pressed && !paste_pressed)) return;
    void *screen = pm_gear_screen();
    if (!screen || pm_editing_text(screen) || !pm_get_context()) return;
    void *inventory = loader->GuiFind(screen, "#inventory_panel");
    if (!inventory) return;
    const char *names[] = {"#copy", "#paste"};
    const bool pressed[] = {copy_pressed, paste_pressed};
    for (unsigned i = 0; i < sizeof pressed / sizeof pressed[0]; ++i) {
        if (!pressed[i]) continue;
        void *button = loader->GuiFind(inventory, names[i]);
        if (button && loader->GuiIsShown(button)) loader->GuiClick(button);
    }
}

static void pm_poll_loadout_shortcuts(void) {
    if (!loader->IsGameFocused || !loader->IsGameFocused()) {
        pm_hotkeys_focused = false;
        return;
    }
    const bool ctrl_only = (GetAsyncKeyState(VK_CONTROL) & 0x8000) &&
        !((GetAsyncKeyState(VK_SHIFT) | GetAsyncKeyState(VK_MENU) |
           GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) & 0x8000);
    pm_loadout_shortcuts((GetAsyncKeyState('C') & 0x8000) != 0,
                         (GetAsyncKeyState('V') & 0x8000) != 0,
                         pm_hotkeys_focused && ctrl_only);
    pm_hotkeys_focused = true;
}

static void pm_frame(const DK2ML_Event *event,void *user) {
    (void)event;(void)user;
    pm_poll_loadout_shortcuts();
    sc_frame();
    if (!pm_open || !pm_gear_screen()) {
        pm_open = false;
        pm_capture_input(false);
        return;
    }
    pm_capture_input(pm_wants_input());
    const bool has_selection = pm_get_context();
    if(pm_load_due())pm_reload();
    if(pm_begin("Loadout presets##r5k_gmo",&pm_open,pm_window_flags)) {
        if (!has_selection) {
            pm_text("Select a trooper to use loadout presets.");
        } else if(pm_reload_pending){
            pm_text("Loading preset library...");
            if(pm_button("Close"))pm_open=false;
        } else {
        char unit_name[PM_TEXT]={0};pm_read_static(pm_live_squad,pm_squad_name,unit_name,32);
        pm_text("Unit: %s | Current section: %d troopers",unit_name,pm_context.sections[pm_context.selected_section].count);
        const char *tabs[]={"", "Trooper", "Section", "Unit"};
        for(int k=1;k<=3;++k) {
            if(k>1)pm_same_line(0,-1);
            char label[48];snprintf(label,sizeof label,pm_kind==k?"[%s]":"%s",tabs[k]);
            if(pm_button(label)) {pm_kind=k;pm_selected=-1;pm_selected_file[0]=0;pm_name[0]=0;}
        }
        pm_same_line(0,-1);if(pm_button("Refresh"))pm_reload();
        if(pm_selected>=0 && (pm_library[pm_selected].preset.kind!=pm_kind ||
           !pm_plan(&pm_library[pm_selected].preset,&pm_context,pm_scope,&pm_mapping)))pm_selected=-1;
        const PM_Vec2 list_size={680,250},row_size={0,0};
        int visible=0;
        if(pm_begin_child("Preset library",pm_hash("r5k_gmo_presets"),&list_size,true,0)) {
            for(int i=0;i<pm_library_count;++i) {
                const PM_Preset *p=&pm_library[i].preset;
                if(p->kind!=pm_kind || !pm_plan(p,&pm_context,pm_scope,&pm_mapping))continue;
                ++visible;char label[256];snprintf(label,sizeof label,"%s (%d trooper%s)##preset%d",p->name,p->member_count,p->member_count==1?"":"s",i);
                if(pm_selectable(label,pm_selected==i,0,&row_size)) {
                    pm_selected=i;wcscpy(pm_selected_file,pm_library[i].file);strcpy(pm_name,p->name);
                }
            }
            if(!visible)pm_text("No compatible %s presets saved yet.",pm_kind==1?"trooper":pm_kind==2?"section":"unit");
        }
        pm_end_child();
        const PM_Vec2 field_size={680,0};pm_input("Name","Give this loadout a name",pm_name,sizeof pm_name,&field_size,0,NULL,NULL);
        if(pm_checkbox)pm_checkbox("Include portraits",&pm_include_portraits);
        else if(pm_button(pm_include_portraits?"Include portraits: On":"Include portraits: Off"))pm_include_portraits=!pm_include_portraits;
        if(pm_button(pm_kind==1?"Save current trooper":pm_kind==2?"Save current section":"Save current unit"))pm_save_current();
        if(pm_selected>=0) {
            pm_same_line(0,-1);
            if(pm_button("Rename selected")) {
                pm_trim_name();
                if(pm_text_valid(pm_name,sizeof pm_name,false)) {
                    pm_work=pm_library[pm_selected].preset;strcpy(pm_work.name,pm_name);
                    if(pm_write_preset(pm_library[pm_selected].file,&pm_work)) {pm_reload();strcpy(pm_status,"Preset renamed.");}
                    else strcpy(pm_status,"Could not rename the preset.");
                } else strcpy(pm_status,"Enter a name without quotes or line breaks.");
            }
            pm_same_line(0,-1);if(pm_button("Delete selected"))pm_delete_selected();
            if(pm_selected>=0 && pm_kind==PM_TROOPER) {
                const char *scopes[]={"Apply to current trooper","Apply to current section","Apply to matching troopers in unit"};
                for(int s=0;s<3;++s) {
                    if(s)pm_same_line(0,-1);
                    if(pm_button(scopes[s])) {pm_scope=s;pm_apply();}
                }
            } else if(pm_selected>=0 && pm_button(pm_kind==PM_SECTION?"Apply to current section":"Apply to whole unit"))pm_apply();
        }
        if(pm_status[0])pm_text("%s",pm_status);
        if(pm_button("Close"))pm_open=false;
        }
    }
    // Release at the next frame, so the click closing this window cannot also
    // activate the underlying gear screen during the current input update.
    pm_end();
}
static void pm_open_window(void *item,float x,float y,void *user) {
    (void)item;(void)x;(void)y;(void)user;
    if (!pm_gear_screen()) return;
    pm_open = !pm_open;
    if (pm_open) {
        pm_status[0] = 0;
        pm_request_library();
    }
}
static void pm_layout_loaded(void) {
    pm_open=false;pm_reload_pending=false;pm_capture_input(false);
    if(!layout_active)return;
    void *screen=loader->GuiFind(NULL,"Customization_Screen");
    void *button=loader->GuiFind(screen,"#r5k_preset_button");
    if(!button || loader->GuiSetCallback(button,pm_click_event,pm_open_window,NULL)!=DK2ML_OK)
        loader->Log("Could not bind the loadout preset button.");
}
static bool init_presets(void) {
    pm_game_gui=gmo_require_symbol("g_pGameGUI");
    pm_gui_manager=gmo_require_symbol("g_pGUIManager");
    pm_imgui_context = gmo_require_symbol("GImGui");
    pm_imgui_io = gmo_require_field("ImGuiContext", "IO");
    pm_imgui_mouse_capture = gmo_require_field("ImGuiIO", "WantCaptureMouse");
    pm_imgui_keyboard_capture = gmo_require_field("ImGuiIO", "WantCaptureKeyboard");
    pm_imgui_text_input = gmo_require_field("ImGuiIO", "WantTextInput");
    pm_gui_focused_item = gmo_require_field("GUIManager", "m_pFocusedItem");
    void *input_update=gmo_require_symbol("GUIManager::UpdateInput");
    pm_get_squad=(const void *(*)(const void *))gmo_require_symbol("Roster::GetSquadForTrooper");
    pm_roster_save=(void (*)(void))gmo_require_symbol("Roster::Save");
    pm_update_inventory=(void (*)(void *,void *))gmo_require_symbol("Customize_UpdateInventory");
    pm_update_stats=(void (*)(void *,const void *,bool,void *))gmo_require_symbol("Customize_UpdateEquipmentRelatedStats");
    pm_begin=(bool (*)(const char *,bool *,int))gmo_require_symbol("ImGui::Begin");
    pm_end=(void (*)(void))gmo_require_symbol("ImGui::End");
    pm_text=(void (*)(const char *,...))gmo_require_symbol("ImGui::Text");
    pm_same_line=(void (*)(float,float))gmo_require_symbol("ImGui::SameLine");
    bool button_available=pm_bind_button();
    pm_checkbox=(bool (*)(const char *,bool *))loader->ResolveSymbol("ImGui::Checkbox");
    pm_input=(bool (*)(const char *,const char *,char *,int,const PM_Vec2 *,int,void *,void *))gmo_require_symbol("ImGui::InputTextEx");
    pm_selectable=(bool (*)(const char *,bool,int,const PM_Vec2 *))gmo_require_symbol("ImGui::Selectable");
    pm_begin_child=(bool (*)(const char *,unsigned,const PM_Vec2 *,bool,int))gmo_require_symbol("ImGui::BeginChildEx");
    pm_end_child=(void (*)(void))gmo_require_symbol("ImGui::EndChild");
    pm_gui_selected=gmo_require_field("GameGUI","m_pCustomizeSelection");
    pm_gui_screen=gmo_require_field("GameGUI","m_pCustomizationScreen");
    pm_squad_roster=gmo_require_field("Roster::Squad","roster");
    pm_squad_count=gmo_require_field("Roster::Squad","numInRoster");
    pm_squad_unit=gmo_require_field("Roster::Squad","unit");
    pm_squad_name=gmo_require_field("Roster::Squad","name");
    pm_class_offset=gmo_require_field("Roster::Trooper","className");
    if(!pm_game_gui || !pm_gui_manager || !input_update || !pm_get_squad || !pm_roster_save || !pm_update_inventory || !pm_update_stats || !pm_begin || !pm_end ||
       !pm_text || !pm_same_line || !button_available || !pm_input || !pm_selectable || !pm_begin_child || !pm_end_child ||
       pm_gui_selected<0 || pm_gui_screen<0 || pm_squad_roster<0 || pm_squad_count<0 || pm_squad_unit<0 || pm_squad_name<0 ||
       pm_class_offset<0 || !pm_imgui_context || pm_imgui_io<0 ||
       pm_imgui_mouse_capture<0 || pm_imgui_keyboard_capture<0 || pm_imgui_text_input<0 || pm_gui_focused_item<0 ||
       (unsigned)string_offset+PM_TEXT>(unsigned)hash_offset)return false;
    for(int g=0;g<PM_EQUIPMENT;++g) {
        int64_t value;
        if(gmo_require_enum("Inventory::eType",pm_slot_enums[g],&value)!=DK2ML_OK || value<0 ||
           (uint64_t)inventory_offset+((uint64_t)value+1)*string_size>trooper_size)return false;
        pm_inventory_slots[g]=(int)value;
    }
    const char *flags[]={"ImGuiWindowFlags_AlwaysAutoResize","ImGuiWindowFlags_NoSavedSettings","ImGuiWindowFlags_NoCollapse","ImGuiWindowFlags_NoFocusOnAppearing"};
    for(unsigned i=0;i<sizeof flags/sizeof flags[0];++i) {
        int64_t value;if(gmo_require_enum("ImGuiWindowFlags_",flags[i],&value)!=DK2ML_OK)return false;
        pm_window_flags|=(int)value;
    }
    int64_t click;
    if(gmo_require_enum("GUI::Item::eItemEventType","EVENT_CLICK",&click)!=DK2ML_OK)return false;
    pm_click_event=(int)click;
    if(loader->CreateSafeHook(input_update,pm_gui_input_pre,NULL,NULL)!=DK2ML_OK || loader->EnableHook(input_update)!=DK2ML_OK)return false;
    return loader->Subscribe(DK2ML_EVENT_FRAME,pm_frame,NULL)==DK2ML_OK;
}
#endif
