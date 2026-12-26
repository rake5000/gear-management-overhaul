#ifndef GMO_RAC_SLOT_COUNTS_H
#define GMO_RAC_SLOT_COUNTS_H
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

// Consumer-side ABI for RAC.LoadoutCounts v1, published by braindead12.
// Reference: https://github.com/clueless2000/RealisticAmmoCount/blob/710e337fac03b47aedf12d1abe7e3e0f07ec7ced/source/rac_loadout_counts_api.h
typedef struct {
    uint32_t structSize;
    bool (*GetCount)(const void *,int32_t,int32_t *);
    bool (*SetCount)(void *,int32_t,const char *,int32_t);
    bool (*BeginManagedPaste)(void *);
    void (*EndManagedPaste)(void *);
    bool (*GetSecondaryCount)(const void *,int32_t,int32_t *);
    bool (*SetSecondaryCount)(void *,int32_t,const char *,int32_t);
} GMO_RacApi;
typedef struct { bool have_count,have_secondary; int32_t count,secondary; } GMO_RacCounts;
typedef struct { bool changed,failed; } GMO_RacResult;
static const GMO_RacApi *gmo_rac;
static bool gmo_rac_has_secondary(void){
    return gmo_rac&&gmo_rac->structSize>=sizeof(GMO_RacApi)&&
        gmo_rac->GetSecondaryCount&&gmo_rac->SetSecondaryCount;
}
static void gmo_rac_discover(const DK2ML_Event *event,void *user){
    (void)event;(void)user;
    gmo_rac=NULL;
    if(!loader->GetInterface)return;
    uint32_t version=0;
    const GMO_RacApi *rac=(const GMO_RacApi*)loader->GetInterface("RAC.LoadoutCounts",1,&version);
    if(!rac||version<1||rac->structSize<offsetof(GMO_RacApi,GetSecondaryCount)||
       !rac->GetCount||!rac->SetCount||!rac->BeginManagedPaste||!rac->EndManagedPaste)return;
    gmo_rac=rac;
    loader->Log("GMO: optional RAC.LoadoutCounts v%u connected (secondary counts=%d).",version,gmo_rac_has_secondary());
}
static GMO_RacCounts gmo_rac_capture(const void *trooper,int32_t slot){
    GMO_RacCounts counts={0};
    if(gmo_rac){
        counts.have_count=gmo_rac->GetCount(trooper,slot,&counts.count)&&counts.count>=0;
        if(gmo_rac_has_secondary())
            counts.have_secondary=gmo_rac->GetSecondaryCount(trooper,slot,&counts.secondary)&&counts.secondary>=0;
    }
    return counts;
}
static bool gmo_rac_needs_count(const void *trooper,int32_t slot,GMO_RacCounts counts){
    if(!gmo_rac)return false;
    int32_t existing;
    if(counts.have_count&&(!gmo_rac->GetCount(trooper,slot,&existing)||existing!=counts.count))return true;
    if(counts.have_secondary&&(!gmo_rac_has_secondary()||
       !gmo_rac->GetSecondaryCount(trooper,slot,&existing)||existing!=counts.secondary))return true;
    return false;
}
// Only called for an accepted target inside a successful managed scope,
// after its gear has been applied. The actual resolved item ID is verified by RAC.
static GMO_RacResult gmo_rac_apply(void *trooper,int32_t slot,const char *item,GMO_RacCounts counts){
    GMO_RacResult result={0};
    if(!gmo_rac||!item||!*item)return result;
    int32_t existing;
    if(counts.have_count&&(!gmo_rac->GetCount(trooper,slot,&existing)||existing!=counts.count)){
        if(gmo_rac->SetCount(trooper,slot,item,counts.count))result.changed=true;
        else result.failed=true;
    }
    if(counts.have_secondary){
        if(!gmo_rac_has_secondary())result.failed=true;
        else if(!gmo_rac->GetSecondaryCount(trooper,slot,&existing)||existing!=counts.secondary){
            if(gmo_rac->SetSecondaryCount(trooper,slot,item,counts.secondary))result.changed=true;
            else result.failed=true;
        }
    }
    return result;
}
#endif
