/* DK2 checks both item names and category hashes here. Only grant named
 * items. Category-only queries have no string and must fall through. */
static const char *const universal_names[] = {
    "EmptyCustom1", "EmptyCustom2", "EmptyCustom3", "EmptyCustom4", "EmptyCustom5",
    "EmptyCustom6", "EmptyCustom7", "EmptyCustom8", "EmptyCustom9",
    "EmptySupportGear", "EmptySupportGear2", "EmptySupportGear3", "Crowbar", "GMO_Crowbar"
};
#define GMO_UNIVERSAL_COUNT (sizeof universal_names / sizeof universal_names[0])
static uint32_t universal_hashes[GMO_UNIVERSAL_COUNT];
static int universal_text_offset, universal_hash_offset;

static int universal_binding_pre(DK2ML_Regs *regs, void *user) {
    (void)user;
    const unsigned char *key=(const unsigned char *)(uintptr_t)DK2ML_Arg(regs,1);
    if (!key || !DK2ML_Arg(regs,2)) return DK2ML_CALL_ORIGINAL;
    uint32_t hash;
    memcpy(&hash,key+universal_hash_offset,sizeof hash);
    for (unsigned i=0;i<GMO_UNIVERSAL_COUNT;++i) {
        if (hash!=universal_hashes[i]) continue;
        const char *name;
        memcpy(&name,key+universal_text_offset,sizeof name);
        if (name && strcmp(name,universal_names[i])==0) {
            regs->rax=1;
            return DK2ML_SKIP_ORIGINAL;
        }
    }
    return DK2ML_CALL_ORIGINAL;
}

static bool init_universal_bindings(void) {
    void *target=gmo_require_symbol("ObjectLibrary::IsEquipmentBoundTo");
    universal_text_offset=gmo_require_field("HashedString","m_pString");
    universal_hash_offset=gmo_require_field("HashedString","m_hash");
    int size=(int)gmo_require_size("HashedString");
    if (!target || universal_text_offset<0 || universal_hash_offset<0 ||
        universal_text_offset>size-(int)sizeof(char *) || universal_hash_offset>size-(int)sizeof(uint32_t)) return false;
    for (unsigned i=0;i<GMO_UNIVERSAL_COUNT;++i) universal_hashes[i]=pm_hash(universal_names[i]);
    return loader->CreateSafeHook(target,universal_binding_pre,NULL,NULL)==DK2ML_OK &&
           loader->EnableHook(target)==DK2ML_OK;
}
