/* Application linked to run from slot A (flash sectors 6-7). */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08040000, LENGTH = 256K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}
INCLUDE app_common.ld
