/* DK2 checks both item names and category hashes here. Only grant named
 * Empty templates. Category-only queries have no string and must fall through. */
static const char *const empty_names[] = {
    "EmptyCustom1", "EmptyCustom2", "EmptyCustom3", "EmptyCustom4", "EmptyCustom5",
    "EmptyCustom6", "EmptyCustom7", "EmptyCustom8", "EmptyCustom9",
    "EmptySupportGear", "EmptySupportGear2", "EmptySupportGear3"
};
#define GMO_EMPTY_COUNT (sizeof empty_names / sizeof empty_names[0])
static uint32_t empty_hashes[GMO_EMPTY_COUNT];
static int empty_text_offset, empty_hash_offset;

static int empty_binding_pre(DK2ML_Regs *regs, void *user) {
    (void)user;
    const unsigned char *key=(const unsigned char *)(uintptr_t)DK2ML_Arg(regs,1);
    if (!key || !DK2ML_Arg(regs,2)) return DK2ML_CALL_ORIGINAL;
    uint32_t hash;
    memcpy(&hash,key+empty_hash_offset,sizeof hash);
    for (unsigned i=0;i<GMO_EMPTY_COUNT;++i) {
        if (hash!=empty_hashes[i]) continue;
        const char *name;
        memcpy(&name,key+empty_text_offset,sizeof name);
        if (name && strcmp(name,empty_names[i])==0) {
            regs->rax=1;
            return DK2ML_SKIP_ORIGINAL;
        }
    }
    return DK2ML_CALL_ORIGINAL;
}

static bool init_empty_bindings(void) {
    void *target=gmo_require_symbol("ObjectLibrary::IsEquipmentBoundTo");
    empty_text_offset=gmo_require_field("HashedString","m_pString");
    empty_hash_offset=gmo_require_field("HashedString","m_hash");
    int size=(int)gmo_require_size("HashedString");
    if (!target || empty_text_offset<0 || empty_hash_offset<0 ||
        empty_text_offset>size-(int)sizeof(char *) || empty_hash_offset>size-(int)sizeof(uint32_t)) return false;
    for (unsigned i=0;i<GMO_EMPTY_COUNT;++i) empty_hashes[i]=pm_hash(empty_names[i]);
    return loader->CreateSafeHook(target,empty_binding_pre,NULL,NULL)==DK2ML_OK &&
           loader->EnableHook(target)==DK2ML_OK;
}
