/*
 * updater.h - Receive a new application image over UART into the inactive
 * slot (protocol: common/include/update_proto.h).
 */
#ifndef UPDATER_H
#define UPDATER_H

#include <stdbool.h>

#include "bootctl.h"

/* Never returns: resets after a successful update, on REBOOT, or (when a
 * valid image exists to go back to) after a long idle period. */
void updater_run(bootctl_record_t *rec, const bool slot_valid[2]) __attribute__((noreturn));

#endif /* UPDATER_H */
