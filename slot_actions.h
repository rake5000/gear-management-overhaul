/* Slot actions use the same roster, equip definitions and refresh path as presets. */
#ifndef R5K_SLOT_ACTIONS_H
#define R5K_SLOT_ACTIONS_H
#include <stdlib.h>
#include "notice_position_115.h"
#include "rac_slot_counts.h"

typedef struct { int slot; char names[4][PM_TEXT]; GMO_RacCounts rac; } SC_Bundle;
typedef enum { SC_COPY, SC_PASTE, SC_PASTE_ALL, SC_ACTIONS } SC_Action;
static const char *const sc_action_keys[SC_ACTIONS] = {"copy", "paste", "all"};
static SC_Bundle sc_clipboard = {.slot = -1};
static bool sc_ready, sc_muzzle_swap_ready;
static int sc_item_name, sc_item_tooltip, sc_item_description = -1;
static const char *(*sc_localize)(const char *, bool, bool);
static int sc_binding_offset, sc_swap_offset, sc_firearm_type;
static SC_Action sc_pending;
static SC_Bundle sc_pending_bundle;
static int sc_mouse_pos;
static NoticeVec sc_notice_cursor;
static int sc_notice_flags;
static ULONGLONG sc_notice_until;
static int sc_unlocks_offset,sc_stars_offset,sc_empty_type;
static const void *sc_global_unlocks;
static int sc_global_data_offset, sc_global_count_offset, sc_global_name_offset;
static unsigned sc_global_entry_size;
static void *sc_owner;
static const void *sc_unit;
static char sc_status[256];

static int sc_span(int slot) { return slot==0 || slot==4 ? 4 : 1; }
static bool sc_menu_slot(int slot) { return slot==0 || slot==4 || (slot>=8 && slot<PM_EQUIPMENT); }

static bool sc_capture(const void *trooper,int slot,SC_Bundle *out) {
    if(!trooper || !sc_menu_slot(slot))return false;
    SC_Bundle b={.slot=slot};
    for(int i=0;i<sc_span(slot);++i)
        if(!pm_read_static(slot_at(trooper,pm_inventory_slots[slot+i]),string_offset,b.names[i],PM_TEXT))return false;
    *out=b;return true;
}
static bool sc_capture_copy(const void *trooper,int slot,SC_Bundle *out) {
    if(!sc_capture(trooper,slot,out))return false;
    // Capture once, at the explicit copy action, not in sc_matches().
    if(out->names[0][0]&&(slot==0||slot==4||(slot>=11&&slot<=15)))
        out->rac=gmo_rac_capture(trooper,pm_inventory_slots[slot]);
    return true;
}
static bool sc_matches(const void *target,const SC_Bundle *b) {
    SC_Bundle current;
    return sc_capture(target,b->slot,&current) && !memcmp(current.names,b->names,sizeof b->names);
}
static void sc_store_item(void *trooper,int slot,const char *name) {
    unsigned char *dest=(unsigned char *)trooper+(slot_at(trooper,pm_inventory_slots[slot])-(const unsigned char *)trooper);
    memset(dest,0,string_size);
    strcpy((char *)dest+string_offset,name);
    uint32_t hash=pm_hash(name);
    memcpy(dest+hash_offset,&hash,sizeof hash);
}
static void sc_write(void *target,const SC_Bundle *b) {
    for(int i=0;i<sc_span(b->slot);++i)sc_store_item(target,b->slot+i,b->names[i]);
}
static bool sc_has_unlock(const void *list, int data_offset, int count_offset,
                          unsigned stride, int name_offset, const char *name) {
    if (!list) return false;
    int count;
    memcpy(&count, (const unsigned char *)list + count_offset, sizeof count);
    const unsigned char *entries = pm_pointer(list, data_offset);
    if (!entries || count < 1 || count > 100000) return false;
    for (int i = 0; i < count; ++i) {
        char entry_name[PM_TEXT];
        if (pm_read_static(entries + (size_t)i * stride, name_offset, entry_name, sizeof entry_name)
            && !strcmp(entry_name, name)) return true;
    }
    return false;
}
static bool sc_unlocked(const void *equipment, const void *unlocks, const char *name) {
    unsigned stars, honors;
    memcpy(&stars, (const unsigned char *)equipment + sc_stars_offset, sizeof stars);
    memcpy(&honors, (const unsigned char *)equipment + unlock_cost_offset, sizeof honors);
    return (!stars || sc_has_unlock(sc_global_unlocks, sc_global_data_offset, sc_global_count_offset,
                                    sc_global_entry_size, sc_global_name_offset, name))
        && (!honors || sc_has_unlock(unlocks, list_data_offset, list_count_offset,
                                     string_size, string_offset, name));
}
enum { SC_PICKER_CAPACITY = 512 };
static int sc_picker_items(const void *trooper, int slot, const void **items) {
    GMO_Choices choices = {SC_PICKER_CAPACITY, items, 0, true};
    gmo_choices(trooper, pm_slot_keys[slot], &choices);
    if (choices.items != items || choices.count < 0 || choices.count >= SC_PICKER_CAPACITY) return 0;
    if (gmo_crowbar_picker_ready && !strcmp(pm_slot_keys[slot], "SupportGear3")) gmo_offer_crowbar(&choices);
    return choices.count;
}

static bool sc_in_picker(const void *trooper, int slot, const void *item) {
    const void *items[SC_PICKER_CAPACITY];
    const int count = sc_picker_items(trooper, slot, items);
    for (int i = 0; i < count; ++i)
        if (items[i] == item || (!item && items[i] && gmo_item_type(items[i]) == sc_empty_type)) return true;
    return false;
}

static const char *sc_display_text(const void *item, int offset) {
    if (offset < 0) return NULL;
    const char *label = pm_pointer(item, offset);
    if (!label || !*label) return NULL;
    if (*label != '@') return label;
    const char *translated = sc_localize(label, true, false);
    return translated && *translated && *translated != '@' ? translated : NULL;
}

static const void *sc_same_name(const void *target, const void *unlocks, int slot,
                                const void *wanted, char *name) {
    const bool trace = paste_diagnostics && !strcmp(pm_slot_keys[slot], "Armor");
    if (!sc_fallback_ready || gmo_item_type(wanted) == sc_empty_type) {
        if (trace) loader->Log("GMO armor fallback unavailable: item metadata or localization is unavailable.");
        return NULL;
    }
    const char *label = sc_display_text(wanted, sc_item_tooltip);
    char display[256];
    const char *wanted_id = pm_pointer(wanted, sc_item_name);
    if (!label || strnlen(label, sizeof display) == sizeof display) {
        if (trace) loader->Log("GMO armor fallback item='%s': display name could not be resolved.",
                               wanted_id ? wanted_id : "?");
        return NULL;
    }
    strcpy(display, label);
    const char *description = sc_display_text(wanted, sc_item_description);
    // Keep the copied description across localization lookups for the candidates.
    char *wanted_description = description ? _strdup(description) : NULL;
    const void *items[SC_PICKER_CAPACITY], *match = NULL;
    const char *match_name = NULL;
    bool match_has_description = false;
    const int count = sc_picker_items(target, slot, items);
    unsigned eligible = 0, same_description_count = 0;
    if (trace) loader->Log("GMO armor fallback item='%s' name='%s' picker entries=%d",
                           wanted_id ? wanted_id : "?", display, count);
    for (int i = 0; i < count; ++i) {
        const void *candidate = items[i];
        if (!candidate || candidate == wanted || gmo_item_type(candidate) != gmo_item_type(wanted)) continue;
        const char *candidate_name = pm_pointer(candidate, sc_item_name);
        const char *candidate_label = sc_display_text(candidate, sc_item_tooltip);
        const bool same_name = candidate_label && !strcmp(display, candidate_label);
        const bool usable_id = candidate_name && *candidate_name &&
                               strnlen(candidate_name, PM_TEXT) < PM_TEXT;
        const bool unlocked = usable_id && (same_name || trace) && sc_unlocked(candidate, unlocks, candidate_name);
        if (trace) loader->Log("GMO armor candidate item='%s' name='%s' same name=%d unlocked=%d",
                               candidate_name ? candidate_name : "?", candidate_label ? candidate_label : "?",
                               (int)same_name, (int)unlocked);
        if (!same_name || !unlocked) continue;
        bool duplicate = false;
        for (int j = 0; j < i; ++j) {
            if (items[j] == candidate) { duplicate = true; break; }
        }
        if (duplicate) continue;
        ++eligible;
        const char *candidate_description = wanted_description
            ? sc_display_text(candidate, sc_item_description) : NULL;
        const bool same_description = candidate_description && !strcmp(wanted_description, candidate_description);
        same_description_count += same_description;
        if (!match || (same_description && !match_has_description)) {
            match = candidate;
            match_name = candidate_name;
            match_has_description = same_description;
        }
    }
    free(wanted_description);
    if (trace) loader->Log("GMO armor fallback eligible same-name candidates=%u same description=%u selected='%s'",
                           eligible, same_description_count, match_name ? match_name : "");
    if (!match) return NULL;
    memset(name, 0, PM_TEXT);
    strcpy(name, match_name);
    return match;
}

static bool sc_whole_fallback(const void *source, void *target, const void *unlocks,
                              const unsigned char *before, uint64_t locked,uint64_t *rac_fallback) {
    if (!object_library || !*object_library || !gmo_choices) return false;
    bool nvg_skipped = false;
    unsigned substituted = 0;
    for (int i = 8; i < PM_EQUIPMENT; ++i) {
        const int slot = pm_inventory_slots[i];
        if (el_is_locked(locked, slot)) continue;
        const char *incoming = (const char *)slot_at(source, slot) + string_offset;
        const char *current = (const char *)slot_at(target, slot) + string_offset;
        const char *old = (const char *)before + (size_t)slot * string_size + string_offset;
        if (!*incoming) continue;
        if (nvg_ready && slot == nvg_slot && strncmp(old, current, PM_TEXT) &&
            nvg_is_equipped(current)) {
            const void *installed = get_equipment(*object_library, current);
            void *scratch = malloc(trooper_size);
            bool allowed = false;
            if (scratch && installed && nvg_helmet_allows(target)) {
                memcpy(scratch, target, trooper_size);
                sc_store_item(scratch, i, "");
                allowed = sc_unlocked(installed, unlocks, current) && sc_in_picker(scratch, i, installed);
            }
            free(scratch);
            if (!allowed) {
                nvg_skipped = true;
                unsigned char *destination = (unsigned char *)target + inventory_offset + (size_t)slot * string_size;
                memcpy(destination, before + (size_t)slot * string_size, string_size);
                if (paste_diagnostics)
                    diag_slot("whole loadout", target, slot, old, incoming, "NVG model unavailable");
            }
        }
        if (!strncmp(incoming, current, PM_TEXT) || strncmp(old, current, PM_TEXT)) continue;
        if (nvg_ready && slot == nvg_slot && !nvg_helmet_allows(target)) continue;
        const void *wanted = get_equipment(*object_library, incoming);
        if (!wanted) continue;

        char replacement[PM_TEXT];
        if (sc_same_name(target, unlocks, i, wanted, replacement)) {
            sc_store_item(target, i, replacement);
            if(rac_fallback&&slot>=0&&slot<64)*rac_fallback|=UINT64_C(1)<<slot;
            ++substituted;
            if (slot == nvg_slot) nvg_skipped = false;
            if (paste_diagnostics) diag_slot("whole loadout", target, slot, old, incoming, "same-name fallback");
        }
    }
    if (substituted) {
        snprintf(sc_status, sizeof sc_status, "Used same-name replacements in %u %s.",
                 substituted, substituted == 1 ? "slot" : "slots");
        sc_notice_cursor = (NoticeVec){NAN, NAN};
        sc_notice_until = GetTickCount64() + 2000;
    }
    return nvg_skipped;
}

static bool sc_weapon_allowed(const void *item, const void *target, const void *unlocks,
                              void *scratch, int slot) {
    if (!sc_muzzle_swap_ready || gmo_item_type(item) != sc_firearm_type)
        return can_use(item, target);
    const int muzzle = slot + 3;
    const char *binding = pm_pointer(item, sc_binding_offset);
    if (!binding || strcmp(binding, pm_slot_keys[muzzle]))
        return can_use(item, target);

    // A muzzle variant is offered from its paired base weapon, even if the
    // variant itself fails the ordinary primary/secondary class check.
    const char *base_name = pm_pointer(item, sc_swap_offset);
    if (!base_name || !*base_name || strnlen(base_name, PM_TEXT) == PM_TEXT)
        return can_use(item, target);
    const void *base = get_equipment(*object_library, base_name);
    if (!base || base == item || gmo_item_type(base) != sc_firearm_type)
        return can_use(item, target);
    const char *equipped = (const char *)slot_at(target, pm_inventory_slots[slot]) + string_offset;
    if (!strncmp(equipped, base_name, PM_TEXT)) {
        if (sc_in_picker(target, muzzle, item)) return true;
        // The game can suppress an equipped base even when its ordinary class check fails.
    } else if ((!can_use(base, target) && !sc_in_picker(target, slot, base)) ||
               !sc_unlocked(base, unlocks, base_name)) {
        return false;
    }
    sc_store_item(scratch, slot, base_name);
    return sc_in_picker(scratch, muzzle, item);
}
/* Evaluate dependent pickers with the proposed weapon on a disposable roster
 * snapshot. Do not touch the live trooper until the whole bundle qualifies. */
static const char *sc_rejection(const void *target, const void *unlocks,
                                SC_Bundle *bundle, void *scratch) {
    if (!object_library || !*object_library || !gmo_choices)
        return "Equipment data is unavailable.";
    const int count = sc_span(bundle->slot);
    if (count == 4) {
        memcpy(scratch, target, trooper_size);
        for (int i = 1; i < count; ++i) sc_store_item(scratch, bundle->slot + i, "");
    }
    for (int i = 0; i < count; ++i) {
        const int slot = bundle->slot + i;
        char *name = bundle->names[i];
        if (paste_diagnostics && count == 4) {
            const char *weapon = (const char *)slot_at(scratch, pm_inventory_slots[bundle->slot]) + string_offset;
            loader->Log("GMO paste check slot=%s item='%.47s' staged weapon='%.47s'",
                        pm_slot_keys[slot], name, weapon);
        }
        if (paste_diagnostics && nvg_ready && pm_inventory_slots[slot] == nvg_slot) {
            const char *helmet = (const char *)slot_at(target, nvg_helmet_slot) + string_offset;
            loader->Log("GMO paste NVG check item='%.47s' helmet='%.47s' supports NVG=%d",
                        name, helmet, (int)nvg_helmet_allows(target));
        }
        if (*name) {
            const void *item = get_equipment(*object_library, name);
            if (!item) return "Gear definition is unavailable.";
            if (nvg_ready && pm_inventory_slots[slot] == nvg_slot &&
                nvg_equipment_type(item) != nvg_empty_type && !nvg_helmet_allows(target))
                return "This trooper's headgear cannot take NVGs.";
            const void *candidate_target = count == 4 && i ? scratch : target;
            const bool unlocked = sc_unlocked(item, unlocks, name);
            const bool allowed = unlocked && (count == 4 && !i
                ? sc_weapon_allowed(item, target, unlocks, scratch, slot)
                : sc_in_picker(candidate_target, slot, item));
            if (!allowed) {
                if (!sc_same_name(candidate_target, unlocks, slot, item, name)) {
                    if (!unlocked) return "Gear is locked for this unit.";
                    return count == 4 && !i ? "Weapon is incompatible with this trooper."
                                            : "Gear is unavailable for this trooper.";
                }
            }
        } else if (!i && *((const char *)slot_at(target, pm_inventory_slots[slot]) + string_offset) &&
                   !sc_in_picker(target, slot, NULL)) {
            return "This trooper cannot leave the slot empty.";
        }
        if (count == 4) sc_store_item(scratch, slot, name);
    }
    return NULL;
}
static void sc_refresh(void) {
    void *screen=pm_pointer(*pm_game_gui,pm_gui_screen);
    pm_update_inventory(pm_live_selected,loader->GuiFind(screen,"#inventory_panel"));
    pm_update_stats(pm_live_selected,pm_live_squad,false,screen);
}
static void sc_log_bundle(const SC_Bundle *bundle, const SC_Bundle *before, const void *target,
                          bool all, const char *outcome) {
    for (int i = 0; i < sc_span(bundle->slot); ++i) {
        const int slot = pm_inventory_slots[bundle->slot + i];
        diag_slot(all ? "slot paste to all" : "slot paste", target, slot,
                  before->names[i], bundle->names[i], outcome);
    }
}
static void sc_apply(const SC_Bundle *bundle, bool all, const char *lock_file) {
    void *scratch = malloc(trooper_size);
    if (!scratch) {
        strcpy(sc_status, "Could not check slot compatibility.");
        return;
    }
    unsigned applied = 0, same = 0, blocked = 0, locked = 0, substituted = 0, rac_failed = 0;
    bool gear_changed_any=false;
    void *managed[PM_MEMBERS];
    int managed_count=0;
    const char *reason = NULL;
    const void *unlocks = (const unsigned char *)pm_live_squad + sc_unlocks_offset;
    const int count = all ? pm_context.count : 1;
    for (int i = 0; i < count; ++i) {
        void *target = all ? (void *)(pm_live_roster + (size_t)i * trooper_size) : sc_owner;
        SC_Bundle before;
        if (paste_diagnostics && !sc_capture(target, bundle->slot, &before))
            memset(&before, 0, sizeof before);
        const int native_slot=pm_inventory_slots[bundle->slot];
        const bool matched=sc_matches(target,bundle);
        // A matched item can still have different ammo, but an era-locked
        // slot must never have its count altered either.
        if (el_is_locked(el_trooper_locks(lock_file, target), native_slot)) {
            if(matched&&!bundle->rac.have_count&&!bundle->rac.have_secondary){
                ++same;
                if(paste_diagnostics)sc_log_bundle(bundle,&before,target,all,"already matched");
            }else{
                ++locked;
                if(paste_diagnostics)sc_log_bundle(bundle,&before,target,all,"locked");
            }
            continue;
        }
        SC_Bundle resolved = *bundle;
        const char *rejection = matched ? NULL : sc_rejection(target, unlocks, &resolved, scratch);
        if (rejection) {
            if (paste_diagnostics) sc_log_bundle(bundle, &before, target, all, rejection);
            if (!reason) reason = rejection;
            else if (strcmp(reason, rejection)) reason = "Gear is incompatible or unavailable for these troopers.";
            ++blocked;
            continue;
        }
        const bool fallback = memcmp(bundle->names, resolved.names, sizeof bundle->names) != 0;
        const bool gear_changed=!matched&&!sc_matches(target,&resolved);
        if (!gear_changed&&!gmo_rac_needs_count(target,native_slot,resolved.rac)) {
            if(paste_diagnostics)sc_log_bundle(bundle,&before,target,all,"already matched");
            ++same;
            continue;
        }
        // Also negotiate a scope for non-ammo gear changes: RAC's legacy
        // roster-save heuristics otherwise see them as a whole-loadout paste.
        bool scope=gmo_rac&&gmo_rac->BeginManagedPaste(target);
        if(scope)managed[managed_count++]=target;
        if(gear_changed){
            sc_write(target,&resolved);gear_changed_any=true;
        }
        GMO_RacResult rac_result={0};
        if(scope)rac_result=gmo_rac_apply(target,native_slot,resolved.names[0],resolved.rac);
        else if(gmo_rac_needs_count(target,native_slot,resolved.rac))rac_result.failed=true;
        if(rac_result.failed)++rac_failed;
        if(gear_changed||rac_result.changed){
            if(paste_diagnostics)sc_log_bundle(bundle,&before,target,all,
                gear_changed?(fallback?"same-name fallback":"applied"):"RAC count applied");
            substituted+=gear_changed&&fallback;
            ++applied;
        }else ++same;
    }
    free(scratch);
    // Keep every successful scope active through the native roster save.
    // End refreshes RAC's snapshot and UI after the final gear is in place.
    if(gear_changed_any)pm_roster_save();
    for(int i=0;i<managed_count;++i)gmo_rac->EndManagedPaste(managed[i]);
    if(applied)sc_refresh();
    if (locked || blocked) {
        const char *detail = !applied && blocked ? reason : NULL;
        snprintf(sc_status, sizeof sc_status, "Applied to %u %s. Skipped %u locked, %u unavailable.%s%s",
                 applied, applied == 1 ? "trooper" : "troopers", locked, blocked,
                 detail ? "\n" : "", detail ? detail : "");
    } else if (applied) {
        snprintf(sc_status, sizeof sc_status, "Applied to %u %s.",
                 applied, applied == 1 ? "trooper" : "troopers");
    } else if (rac_failed) {
        strcpy(sc_status, "Equipment unchanged.");
    } else if (same) {
        strcpy(sc_status, all ? "All troopers already match." : "This slot already matches.");
    } else {
        strcpy(sc_status, "No troopers are available.");
    }
    if (substituted) {
        const size_t used = strlen(sc_status);
        snprintf(sc_status + used, sizeof sc_status - used, "\nSame-name replacement used for %u %s.",
                 substituted, substituted == 1 ? "trooper" : "troopers");
    }
    if(rac_failed){
        const size_t used=strlen(sc_status);
        snprintf(sc_status+used,sizeof sc_status-used,"\nRAC counts could not be applied to %u %s.",
                 rac_failed,rac_failed==1?"trooper":"troopers");
    }
}
static void sc_frame(void) {
    if (sc_pending != SC_COPY) {
        const bool all = sc_pending == SC_PASTE_ALL;
        sc_pending = SC_COPY;
        if (pm_get_context() && pm_live_selected == sc_owner && pm_live_squad == sc_unit) {
            char *lock_file = el_read_locks();
            sc_apply(&sc_pending_bundle, all, lock_file);
            free(lock_file);
            sc_notice_until = GetTickCount64() + 2000;
        }
    }
    if (!sc_notice_until) return;
    if (GetTickCount64() >= sc_notice_until || !pm_gear_screen()) {
        sc_notice_until = 0;
        return;
    }
    if (loader->IsGameFocused() && notice_position_115(*pm_imgui_context, &sc_notice_cursor)) {
        if (pm_begin("###r5k_gmo_slot_notice", NULL, sc_notice_flags)) pm_text("%s", sc_status);
        pm_end();
    }
}
static void *sc_inventory(void *screen) {
    return loader->GuiFind(screen, "#inventory_panel");
}
static void *sc_button(void *inventory, int slot, SC_Action action, bool disabled) {
    char name[64];
    snprintf(name, sizeof name, "#r5k_slot_%s_%s%s", pm_slot_keys[slot],
             sc_action_keys[action], disabled ? "_disabled" : "");
    return loader->GuiFind(inventory, name);
}
static void sc_update_buttons(void *inventory, int slot) {
    if (!inventory || !sc_menu_slot(slot)) return;
    const bool ready = sc_clipboard.slot == slot;
    void *button = sc_button(inventory, slot, SC_PASTE, false);
    void *disabled = sc_button(inventory, slot, SC_PASTE, true);
    if (!button || !disabled) return;
    loader->GuiShow(button, ready);
    loader->GuiShow(disabled, !ready);
}
static void sc_click(void *item, float x, float y, void *user) {
    (void)item; (void)x; (void)y;
    const unsigned command = (unsigned)(uintptr_t)user;
    const int slot = (int)(command / SC_ACTIONS);
    const SC_Action action = command % SC_ACTIONS;
    if (!sc_menu_slot(slot) || sc_pending != SC_COPY || !pm_get_context()) return;
    if (action == SC_COPY) {
        const int previous = sc_clipboard.slot;
        if (sc_capture_copy(pm_live_selected, slot, &sc_clipboard)) {
            void *screen = pm_pointer(*pm_game_gui, pm_gui_screen);
            void *inventory = sc_inventory(screen);
            if (previous != slot) sc_update_buttons(inventory, previous);
            sc_update_buttons(inventory, slot);
        }
        return;
    }
    if (action == SC_PASTE && sc_clipboard.slot != slot) return;
    const unsigned char *io = pm_current_io();
    sc_notice_cursor = (NoticeVec){NAN, NAN};
    if (io) memcpy(&sc_notice_cursor, io + sc_mouse_pos, sizeof sc_notice_cursor);
    if (action == SC_PASTE_ALL) {
        if (!sc_capture_copy(pm_live_selected, slot, &sc_pending_bundle)) {
            strcpy(sc_status, "Could not read this equipment slot.");
            sc_notice_until = GetTickCount64() + 2000;
            return;
        }
    } else {
        sc_pending_bundle = sc_clipboard;
    }
    sc_owner = pm_live_selected;
    sc_unit = pm_live_squad;
    sc_pending = action;
}
static void sc_bind(void *screen) {
    if (!sc_ready) return;
    void *inventory = sc_inventory(screen);
    if (!inventory) return;
    for (int slot = 0; slot < PM_EQUIPMENT; ++slot) {
        if (!sc_menu_slot(slot)) continue;
        for (SC_Action action = SC_COPY; action < SC_ACTIONS; ++action) {
            void *button = sc_button(inventory, slot, action, false);
            const uintptr_t command = (uintptr_t)slot * SC_ACTIONS + action;
            if (button && loader->GuiSetCallback(button, pm_click_event, sc_click,
                                                  (void *)command) == DK2ML_OK && action != SC_PASTE)
                loader->GuiShow(button, 1);
        }
        sc_update_buttons(inventory, slot);
    }
}
static bool sc_init_notice(void) {
    sc_mouse_pos = gmo_require_field("ImGuiIO", "MousePos");
    if (sc_mouse_pos < 0 || gmo_require_size("ImVec2") != sizeof(NoticeVec)) return false;
    static const char *const flags[] = {
        "ImGuiWindowFlags_NoDecoration", "ImGuiWindowFlags_AlwaysAutoResize",
        "ImGuiWindowFlags_NoSavedSettings", "ImGuiWindowFlags_NoInputs",
        "ImGuiWindowFlags_NoFocusOnAppearing", "ImGuiWindowFlags_NoBringToFrontOnFocus"
    };
    for (unsigned i = 0; i < sizeof flags / sizeof flags[0]; ++i) {
        int64_t flag;
        if (gmo_require_enum("ImGuiWindowFlags_", flags[i], &flag) != DK2ML_OK) return false;
        sc_notice_flags |= (int)flag;
    }
    return true;
}
static void sc_init(void) {
    sc_localize = (const char *(*)(const char *, bool, bool))
        loader->ResolveSymbol("?GetTextForId@Loca@@YAPEBDPEBD_N1@Z");
    const int name = loader->GetFieldOffset("Equipment_Template", "name");
    const int text = loader->GetFieldOffset("HashedString", "m_pString");
    sc_item_tooltip = loader->GetFieldOffset("Equipment_Template", "tooltip");
    sc_item_name = name + text;
    sc_binding_offset = loader->GetFieldOffset("Equipment_Template", "inventoryBinding");
    sc_swap_offset = loader->GetFieldOffset("EqpFirearm_Template", "suppressedSwitch");
    const unsigned equipment_size = loader->GetTypeSize("Equipment_Template");
    const int description = loader->GetFieldOffset("Equipment_Template", "description");
    if (description >= 0 && (unsigned)description + sizeof(const char *) <= equipment_size)
        sc_item_description = description;
    sc_fallback_ready = sc_localize && name >= 0 && text >= 0 && sc_item_tooltip >= 0 &&
        (unsigned)sc_item_name + sizeof(const char *) <= equipment_size &&
        (unsigned)sc_item_tooltip + sizeof(const char *) <= equipment_size;
    const unsigned firearm_size = loader->GetTypeSize("EqpFirearm_Template");
    int64_t firearm_type;
    sc_muzzle_swap_ready = sc_binding_offset >= 0 && sc_swap_offset >= 0 &&
        (unsigned)sc_binding_offset + sizeof(const char *) <= equipment_size &&
        (unsigned)sc_swap_offset >= equipment_size &&
        (unsigned)sc_swap_offset + sizeof(const char *) <= firearm_size &&
        loader->GetEnumValue("EquipmentType::eType", "FIREARM", &firearm_type) == DK2ML_OK;
    if (sc_muzzle_swap_ready) sc_firearm_type = (int)firearm_type;
    sc_unlocks_offset=gmo_require_field("Roster::Squad","unlockedEquipment");
    sc_stars_offset=gmo_require_field("Equipment_Template","unlockCost");
    sc_global_unlocks = gmo_require_symbol("UnlockedSaves::g_unlockedItems");
    sc_global_data_offset = gmo_require_field("List<UnlockedSaves::sItem>", "m_list");
    sc_global_count_offset = gmo_require_field("List<UnlockedSaves::sItem>", "m_elements");
    sc_global_name_offset = gmo_require_field("UnlockedSaves::sItem", "name");
    sc_global_entry_size = gmo_require_size("UnlockedSaves::sItem");
    if (sc_global_name_offset >= 0) sc_global_name_offset += string_offset;
    int64_t empty;
    sc_ready=sc_init_notice() && sc_global_unlocks && sc_global_data_offset>=0 && sc_global_count_offset>=0 &&
             sc_global_name_offset>=0 &&
             (unsigned)sc_global_name_offset+PM_TEXT<=sc_global_entry_size && gmo_choices && sc_unlocks_offset>=0 && sc_stars_offset>=0 &&
             gmo_require_enum("EquipmentType::eType","EMPTY",&empty)==DK2ML_OK;
    if(sc_ready)sc_empty_type=(int)empty;
    if(!sc_ready)loader->Log("GMO slot actions unavailable.");
}
#endif
