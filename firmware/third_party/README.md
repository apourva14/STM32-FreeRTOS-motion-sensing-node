# Third-party code

Copied unmodified from upstream (only the files this project compiles), except
where noted. Each folder keeps its upstream licence file.

| Folder | What | Version | Source | Licence |
|---|---|---|---|---|
| `FreeRTOS-Kernel/` | the real-time kernel | V11.1.0 | https://github.com/FreeRTOS/FreeRTOS-Kernel (tag V11.1.0) | MIT |
| `fatfs/` | FAT file system for the SD card | R0.15a | http://elm-chan.org/fsw/ff/ (ff15a.zip) | FatFs licence (BSD-style, 1 clause) |

Files taken from FreeRTOS-Kernel: `tasks.c queue.c list.c timers.c
stream_buffer.c include/ portable/GCC/ARM_CM4F/ portable/MemMang/heap_4.c`.
Our kernel settings are in `firmware/app/FreeRTOSConfig.h`.

Files taken from FatFs: `ff.c ff.h diskio.h ffconf.h`. `ffconf.h` is the
configuration file FatFs expects you to edit; our changes are marked
`motion-node:`. The low-level disk functions FatFs calls (`disk_read`,
`disk_write`, ...) are ours, in `firmware/drivers/sd_diskio.c`.
