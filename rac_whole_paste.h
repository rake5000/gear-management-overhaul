#ifndef GMO_RAC_WHOLE_PASTE_H
#define GMO_RAC_WHOLE_PASTE_H

// A native full loadout paste can run several CopyTrooperLoadoutTo calls
// before Roster::Save, and RAC's outer native post-hook may run either
// before or after GMO's. Hold the scopes until that outer call returns.
static int rac_whole_copied_offset=-1;
static const int rac_whole_slots[]={0,4,11,12,13,14,15};
enum { RAC_WHOLE_SLOTS=sizeof rac_whole_slots/sizeof rac_whole_slots[0] };
struct GMO_RacWholePaste {
    struct GMO_RacWholePaste *previous;
    const void *source;
    void *managed[PM_MEMBERS];
    int count;
    GMO_RacCounts counts[RAC_WHOLE_SLOTS];
    char names[RAC_WHOLE_SLOTS][PM_TEXT];
    unsigned failed;
};
static GMO_RacWholePaste *rac_whole_active;

static bool rac_whole_scoped(const GMO_RacWholePaste *scope,const void *trooper){
    if(!scope)return false;
    for(int i=0;i<scope->count;i++)if(scope->managed[i]==trooper)return true;
    return false;
}
static void rac_whole_add(GMO_RacWholePaste *scope,void *trooper){
    if(!scope||!trooper||trooper==scope->source||rac_whole_scoped(scope,trooper))return;
    if(scope->count<PM_MEMBERS&&gmo_rac->BeginManagedPaste(trooper))
        scope->managed[scope->count++]=trooper;
}
static void rac_whole_capture(GMO_RacWholePaste *scope,const void *source){
    scope->source=source;
    memset(scope->counts,0,sizeof scope->counts);
    memset(scope->names,0,sizeof scope->names);
    if(!source)return;
    for(unsigned i=0;i<RAC_WHOLE_SLOTS;i++){
        int slot=pm_inventory_slots[rac_whole_slots[i]];
        if(pm_read_static(slot_at(source,slot),string_offset,scope->names[i],PM_TEXT)&&scope->names[i][0])
            scope->counts[i]=gmo_rac_capture(source,slot);
    }
}
static GMO_RacWholePaste *gmo_rac_whole_begin(void *gui,bool all){
    if(!gmo_rac||!gui||rac_whole_copied_offset<0)return NULL;
    void *selected=pm_pointer(gui,pm_gui_selected);
    const void *source=pm_pointer(gui,rac_whole_copied_offset);
    if(!selected||!source)return NULL;
    GMO_RacWholePaste *scope=calloc(1,sizeof *scope);
    if(!scope)return NULL;
    scope->previous=rac_whole_active;
    rac_whole_active=scope;
    rac_whole_capture(scope,source);
    if(all){
        // The legacy RAC Paste-All hook may copy to same-family members
        // even when native equipment paste skipped them. Temporarily mark
        // the whole recipient roster; only actual CopyTrooperLoadoutTo
        // recipients may receive new counts.
        const unsigned char *squad=pm_get_squad(selected);
        if(squad){
            int count;memcpy(&count,squad+pm_squad_count,sizeof count);
            if(count>0&&count<=PM_MEMBERS){
                unsigned char *roster=(unsigned char*)squad+pm_squad_roster;
                for(int i=0;i<count;i++)rac_whole_add(scope,roster+(size_t)i*trooper_size);
            }
        }
    }
    rac_whole_add(scope,selected);
    return scope;
}
static void gmo_rac_whole_prepare(const void *source,void *target){
    GMO_RacWholePaste *scope=rac_whole_active;
    if(!scope)return;
    if(source!=scope->source)rac_whole_capture(scope,source);
    rac_whole_add(scope,target);
}
static void gmo_rac_whole_apply(const void *source,void *target,uint64_t locked,uint64_t fallback){
    GMO_RacWholePaste *scope=rac_whole_active;
    if(!scope||source!=scope->source||source==target||!rac_whole_scoped(scope,target))return;
    for(unsigned i=0;i<RAC_WHOLE_SLOTS;i++){
        int slot=pm_inventory_slots[rac_whole_slots[i]];
        if(el_is_locked(locked,slot)||(!scope->counts[i].have_count&&!scope->counts[i].have_secondary))continue;
        char equipped[PM_TEXT];
        if(!pm_read_static(slot_at(target,slot),string_offset,equipped,sizeof equipped)||!equipped[0])continue;
        // Exact final item match includes already-matching gear. If GMO
        // deliberately selected a same-name substitute, it is accepted too.
        if(strcmp(equipped,scope->names[i])&&!el_is_locked(fallback,slot))continue;
        GMO_RacResult result=gmo_rac_apply(target,slot,equipped,scope->counts[i]);
        scope->failed+=result.failed;
    }
}
static void gmo_rac_whole_end(GMO_RacWholePaste *scope){
    if(!scope||scope!=rac_whole_active)return;
    for(int i=0;i<scope->count;i++)gmo_rac->EndManagedPaste(scope->managed[i]);
    if(scope->failed)loader->Log("GMO: RAC whole-loadout paste could not transfer %u slot count(s).",scope->failed);
    rac_whole_active=scope->previous;
    free(scope);
}
#endif
