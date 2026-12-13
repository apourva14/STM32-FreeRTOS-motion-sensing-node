/*
 * bootctl.h - Boot-control state shared by the bootloader and the application.
 *
 * The state answers three questions on every boot:
 *   - Which slot is known to be good?            (active_slot)
 *   - Is there a new image waiting to be tried?  (pending_slot, trials_left)
 *   - Did the application ask for the updater?   (flags)
 *
 * Storage is an append-only log of 32-byte records in two flash sectors
 * (ping-pong). The newest record with a valid CRC wins. A power cut while a
 * record is written leaves a record with a bad CRC, which is ignored, so the
 * previous state survives. A sector is only erased when the log moves to it,
 * and at that moment the newest record lives in the other sector, so an
 * interrupted erase loses nothing either.
 *
 * The decision logic (bootctl_decide) is a pure function so it can be
 * unit-tested on the PC with every combination of inputs.
 */
#ifndef BOOTCTL_H
#define BOOTCTL_H

#include <stdbool.h>
#include <stdint.h>

#define BOOTCTL_MAGIC               0xB007C7A1u
#define BOOTCTL_MAX_TRIALS          3u
#define BOOTCTL_FLAG_UPDATE_REQUEST 0x01u

/* Why the most recent record was written. Shown by the app's `info` command. */
typedef enum {
    BOOT_EVT_NONE = 0,
    BOOT_EVT_FIRST_BOOT,        /* no record yet: adopted the first valid slot */
    BOOT_EVT_TRIAL,             /* booting a freshly installed image           */
    BOOT_EVT_CONFIRMED,         /* the app confirmed the new image is healthy  */
    BOOT_EVT_ROLLBACK_TRIALS,   /* new image used up its trials: rolled back   */
    BOOT_EVT_ROLLBACK_INVALID,  /* new image failed validation: rolled back    */
    BOOT_EVT_FALLBACK,          /* active image corrupt: booted the other slot */
    BOOT_EVT_UPDATE_REQUESTED,  /* app asked to enter the updater              */
    BOOT_EVT_UPDATE_INSTALLED,  /* updater wrote a new image, trial pending    */
} bootctl_event_t;

typedef struct {
    uint32_t magic;         /* BOOTCTL_MAGIC                                */
    uint32_t seq;           /* increases by one with every record written   */
    uint8_t  active_slot;   /* last confirmed-good slot, or SLOT_NONE       */
    uint8_t  pending_slot;  /* slot on trial, or SLOT_NONE                  */
    uint8_t  trials_left;   /* boots left before the trial is rolled back   */
    uint8_t  flags;         /* BOOTCTL_FLAG_*                               */
    uint32_t last_event;    /* bootctl_event_t                              */
    uint32_t reserved[3];   /* zero; room for future fields                 */
    uint32_t crc;           /* STM32 word CRC of the preceding 7 words      */
} bootctl_record_t;

_Static_assert(sizeof(bootctl_record_t) == 32, "record must be 32 bytes");

/* Flash access, injected so the same code runs on the MCU and in host tests. */
typedef struct {
    const uint8_t *sector[2];   /* where each log sector can be read      */
    uint32_t sector_size;
    void *ctx;
    /* Erase log sector `which` (0 or 1) to 0xFF. Return 0 on success. */
    int (*erase)(void *ctx, unsigned which);
    /* Program `len` bytes (multiple of 4) at `dst`, which points into one of
     * the sectors above. Flash can only clear bits. Return 0 on success. */
    int (*program)(void *ctx, const uint8_t *dst, const void *src, uint32_t len);
} bootctl_store_t;

/* Fill *rec with the newest valid record. Returns false (and fills defaults:
 * no active slot, nothing pending) if the log holds no valid record. */
bool bootctl_load(const bootctl_store_t *store, bootctl_record_t *rec);

/* Append *rec as the newest record (sets seq and crc). Returns 0 on success. */
int bootctl_save(const bootctl_store_t *store, bootctl_record_t *rec);

/* ---- Boot decision (bootloader) ---------------------------------------- */

typedef enum {
    BOOT_ACTION_JUMP,      /* boot `slot`                     */
    BOOT_ACTION_UPDATER,   /* stay in the bootloader's updater */
} boot_action_t;

typedef struct {
    boot_action_t action;
    uint8_t slot;          /* valid when action == BOOT_ACTION_JUMP */
    bool record_changed;   /* caller must bootctl_save() the record */
} boot_decision_t;

/* Decide what to boot. May modify *rec (then record_changed is true).
 * slot_valid[i] says whether slot i holds an image that passed validation. */
boot_decision_t bootctl_decide(bootctl_record_t *rec, const bool slot_valid[2]);

/* ---- Application side -------------------------------------------------- */

/* True if `running_slot` is on trial and has not been confirmed yet. */
bool bootctl_is_trial(const bootctl_record_t *rec, uint8_t running_slot);

/* Mark the running trial image as good. Returns true if *rec changed. */
bool bootctl_confirm(bootctl_record_t *rec, uint8_t running_slot);

/* Ask the bootloader to start the updater on the next reset. */
void bootctl_request_update(bootctl_record_t *rec);

/* ---- Updater side ------------------------------------------------------ */

/* Slot the updater should write: the one that is not known-good. */
uint8_t bootctl_update_target(const bootctl_record_t *rec);

/* Record that a new image was installed in `slot` and must be tried. */
void bootctl_mark_installed(bootctl_record_t *rec, uint8_t slot);

const char *bootctl_event_str(uint32_t event);

#endif /* BOOTCTL_H */
