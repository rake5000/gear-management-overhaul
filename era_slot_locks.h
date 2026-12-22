#ifndef R5K_ERA_SLOT_LOCKS_H
#define R5K_ERA_SLOT_LOCKS_H

#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <wchar.h>

static unsigned el_inventory_count;
static const char *el_group_names[64];
static int el_trooper_name, el_squad_name;
static bool el_ready;

static char *el_read_locks(void) {
    if (!el_ready || !GetModuleHandleW(L"dk2_eras_ui_enhancements.dll")) return NULL;
    const wchar_t *dir = loader->GetConfigDir();
    const wchar_t *marker = dir ? wcsstr(dir, L"\\dk2ml\\") : NULL;
    if (!marker) return NULL;
    const wchar_t suffix[] = L"\\dk2ml\\dk2_eras_ui_enhancements\\loadouts.ini";
    wchar_t path[MAX_PATH];
    const size_t prefix = (size_t)(marker - dir);
    if (prefix + sizeof suffix / sizeof suffix[0] > MAX_PATH) return NULL;
    memcpy(path, dir, prefix * sizeof *path);
    wcscpy(path + prefix, suffix);

    FILE *file = _wfopen(path, L"rb");
    if (!file) return NULL;
    char *text = NULL;
    if (!fseek(file, 0, SEEK_END)) {
        const long size = ftell(file);
        if (size > 0 && size <= 8 * 1024 * 1024 && !fseek(file, 0, SEEK_SET)) {
            text = malloc((size_t)size + 1);
            if (text) {
                if (fread(text, 1, (size_t)size, file) == (size_t)size) text[size] = 0;
                else { free(text); text = NULL; }
            }
        }
    }
    fclose(file);
    return text;
}

static uint64_t el_section_locks(const char *text, const char *key) {
    uint64_t mask = 0;
    bool matching = false;
    const size_t key_length = strlen(key);
    for (const char *line = text; *line;) {
        const char *end = strchr(line, '\n');
        if (!end) end = line + strlen(line);
        const char *next = *end ? end + 1 : end;
        if (end > line && end[-1] == '\r') --end;
        const size_t length = (size_t)(end - line);
        if (length >= 2 && line[0] == '[' && end[-1] == ']') {
            matching = length == key_length + 2 && !memcmp(line + 1, key, key_length);
        } else if (matching && length >= 7 && !memcmp(line, "locked=", 7)) {
            mask = 0;
            const char *token = line + 7;
            while (token < end) {
                const char *space = memchr(token, ' ', (size_t)(end - token));
                if (!space) space = end;
                const size_t token_length = (size_t)(space - token);
                for (unsigned slot = 0; token_length && slot < el_inventory_count; ++slot) {
                    const char *name = el_group_names[slot];
                    if (name && strlen(name) == token_length && !memcmp(token, name, token_length))
                        mask |= UINT64_C(1) << slot;
                }
                token = space < end ? space + 1 : end;
            }
        }
        line = next;
    }
    return mask;
}

static bool el_is_locked(uint64_t mask, int slot) {
    return slot >= 0 && slot < 64 && (mask & (UINT64_C(1) << slot)) != 0;
}

static uint64_t el_trooper_locks(const char *text, const void *trooper);
#endif
