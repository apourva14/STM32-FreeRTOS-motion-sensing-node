/*
 * bootctl.c - Boot-control log and A/B boot decision. Portable C, unit-tested
 * on the host (tests/host/test_bootctl.c) against a simulated NOR flash.
 */
#include "bootctl.h"

#include <string.h>

#include "crc32.h"
#include "flash_layout.h"

#define RECORD_SIZE   ((uint32_t)sizeof(bootctl_record_t))
#define RECORD_WORDS  ((RECORD_SIZE / 4u) - 1u)   /* words covered by the CRC */

static uint32_t record_crc(const bootctl_record_t *rec)
{
    return crc32_stm32_words((const uint32_t *)rec, RECORD_WORDS);
}

static bool record_is_valid(const bootctl_record_t *rec)
{
    return rec->magic == BOOTCTL_MAGIC && rec->crc == record_crc(rec);
}

static bool record_is_blank(const uint8_t *p)
{
    for (uint32_t i = 0; i < RECORD_SIZE; i++) {
        if (p[i] != 0xFFu) {
            return false;
        }
    }
    return true;
}

static void record_defaults(bootctl_record_t *rec)
{
    memset(rec, 0, sizeof *rec);
    rec->magic = BOOTCTL_MAGIC;
    rec->active_slot = SLOT_NONE;
    rec->pending_slot = SLOT_NONE;
    rec->last_event = BOOT_EVT_NONE;
}

/* Location of the newest valid record. */
typedef struct {
    bool found;
    unsigned sector;
    uint32_t index;
    uint32_t seq;
} newest_t;

static newest_t find_newest(const bootctl_store_t *store, bootctl_record_t *out)
{
    newest_t n = { .found = false };
    const uint32_t per_sector = store->sector_size / RECORD_SIZE;

    for (unsigned s = 0; s < 2u; s++) {
        for (uint32_t i = 0; i < per_sector; i++) {
            bootctl_record_t rec;
            /* memcpy: flash contents may be unaligned in a host buffer */
            memcpy(&rec, store->sector[s] + i * RECORD_SIZE, sizeof rec);
            if (!record_is_valid(&rec)) {
                continue;
            }
            if (!n.found || rec.seq > n.seq) {
                n.found = true;
                n.sector = s;
                n.index = i;
                n.seq = rec.seq;
                if (out != NULL) {
                    *out = rec;
                }
            }
        }
    }
    return n;
}

bool bootctl_load(const bootctl_store_t *store, bootctl_record_t *rec)
{
    newest_t n = find_newest(store, rec);
    if (!n.found) {
        record_defaults(rec);
        return false;
    }
    return true;
}

int bootctl_save(const bootctl_store_t *store, bootctl_record_t *rec)
{
    const uint32_t per_sector = store->sector_size / RECORD_SIZE;
    newest_t n = find_newest(store, NULL);

    unsigned sector = 0;
    uint32_t index = 0;
    bool need_erase = false;

    if (n.found) {
        /* Next blank slot after the newest record in the same sector. A
         * half-written (non-blank, invalid) record is skipped, never reused. */
        sector = n.sector;
        index = n.index + 1u;
        while (index < per_sector &&
               !record_is_blank(store->sector[sector] + index * RECORD_SIZE)) {
            index++;
        }
        if (index >= per_sector) {
            /* Sector full: move the log to the other sector. */
            sector ^= 1u;
            index = 0;
            need_erase = true;
        }
        rec->seq = n.seq + 1u;
    } else {
        /* Empty or fully corrupt log: start fresh in sector 0. */
        need_erase = !record_is_blank(store->sector[0]);
        rec->seq = 1u;
    }

    if (need_erase && store->erase(store->ctx, sector) != 0) {
        return -1;
    }

    rec->magic = BOOTCTL_MAGIC;
    rec->crc = record_crc(rec);

    const uint8_t *dst = store->sector[sector] + index * RECORD_SIZE;
    if (store->program(store->ctx, dst, rec, RECORD_SIZE) != 0) {
        return -2;
    }
    if (memcmp(dst, rec, RECORD_SIZE) != 0) {
        return -3;   /* read-back verify failed */
    }
    return 0;
}

boot_decision_t bootctl_decide(bootctl_record_t *rec, const bool slot_valid[2])
{
    boot_decision_t d = { .action = BOOT_ACTION_UPDATER, .slot = SLOT_NONE, .record_changed = false };
    uint32_t event = BOOT_EVT_NONE;

    /* 1. The application asked for the updater (one-shot flag). */
    if (rec->flags & BOOTCTL_FLAG_UPDATE_REQUEST) {
        rec->flags &= (uint8_t)~BOOTCTL_FLAG_UPDATE_REQUEST;
        rec->last_event = BOOT_EVT_UPDATE_REQUESTED;
        d.record_changed = true;
        return d;
    }

    /* 2. A new image is waiting to be tried. */
    if (rec->pending_slot < SLOT_COUNT) {
        const uint8_t p = rec->pending_slot;
        if (!slot_valid[p]) {
            event = BOOT_EVT_ROLLBACK_INVALID;
        } else if (rec->trials_left == 0u) {
            event = BOOT_EVT_ROLLBACK_TRIALS;
        } else {
            rec->trials_left--;
            rec->last_event = BOOT_EVT_TRIAL;
            d.action = BOOT_ACTION_JUMP;
            d.slot = p;
            d.record_changed = true;
            return d;
        }
        /* Roll back: forget the pending image, fall through to the good one. */
        rec->pending_slot = SLOT_NONE;
        rec->trials_left = 0;
        rec->last_event = event;
        d.record_changed = true;
    } else if (rec->pending_slot != SLOT_NONE) {
        /* Out-of-range value: treat as nothing pending. */
        rec->pending_slot = SLOT_NONE;
        d.record_changed = true;
    }

    /* 3. The known-good image. */
    if (rec->active_slot < SLOT_COUNT && slot_valid[rec->active_slot]) {
        d.action = BOOT_ACTION_JUMP;
        d.slot = rec->active_slot;
        return d;
    }

    /* 4. No good image recorded yet (first boot after factory flashing), or
     *    the good image got corrupted: adopt another valid slot. */
    uint8_t candidate = SLOT_NONE;
    if (rec->active_slot < SLOT_COUNT) {
        const uint8_t other = (uint8_t)(rec->active_slot ^ 1u);
        if (slot_valid[other]) {
            candidate = other;
            if (event == BOOT_EVT_NONE) {
                event = BOOT_EVT_FALLBACK;
            }
        }
    } else {
        for (uint8_t s = 0; s < SLOT_COUNT && candidate == SLOT_NONE; s++) {
            if (slot_valid[s]) {
                candidate = s;
                if (event == BOOT_EVT_NONE) {
                    event = BOOT_EVT_FIRST_BOOT;
                }
            }
        }
    }
    if (candidate != SLOT_NONE) {
        rec->active_slot = candidate;
        rec->last_event = event;
        d.action = BOOT_ACTION_JUMP;
        d.slot = candidate;
        d.record_changed = true;
        return d;
    }

    /* 5. Nothing bootable: stay in the updater. */
    return d;
}

bool bootctl_is_trial(const bootctl_record_t *rec, uint8_t running_slot)
{
    return rec->pending_slot == running_slot;
}

bool bootctl_confirm(bootctl_record_t *rec, uint8_t running_slot)
{
    if (!bootctl_is_trial(rec, running_slot)) {
        return false;
    }
    rec->active_slot = running_slot;
    rec->pending_slot = SLOT_NONE;
    rec->trials_left = 0;
    rec->last_event = BOOT_EVT_CONFIRMED;
    return true;
}

void bootctl_request_update(bootctl_record_t *rec)
{
    rec->flags |= BOOTCTL_FLAG_UPDATE_REQUEST;
}

uint8_t bootctl_update_target(const bootctl_record_t *rec)
{
    return (rec->active_slot < SLOT_COUNT) ? (uint8_t)(rec->active_slot ^ 1u) : 0u;
}

void bootctl_mark_installed(bootctl_record_t *rec, uint8_t slot)
{
    rec->pending_slot = slot;
    rec->trials_left = BOOTCTL_MAX_TRIALS;
    rec->last_event = BOOT_EVT_UPDATE_INSTALLED;
}

const char *bootctl_event_str(uint32_t event)
{
    switch (event) {
    case BOOT_EVT_NONE:              return "none";
    case BOOT_EVT_FIRST_BOOT:        return "first boot";
    case BOOT_EVT_TRIAL:             return "trial boot";
    case BOOT_EVT_CONFIRMED:         return "confirmed";
    case BOOT_EVT_ROLLBACK_TRIALS:   return "rollback: trial budget exhausted";
    case BOOT_EVT_ROLLBACK_INVALID:  return "rollback: new image invalid";
    case BOOT_EVT_FALLBACK:          return "fallback: active image invalid";
    case BOOT_EVT_UPDATE_REQUESTED:  return "update requested";
    case BOOT_EVT_UPDATE_INSTALLED:  return "update installed";
    }
    return "?";
}
