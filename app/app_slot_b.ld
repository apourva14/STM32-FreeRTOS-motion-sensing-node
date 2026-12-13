/* Application linked to run from slot B (flash sectors 8-9). */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08080000, LENGTH = 256K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}
INCLUDE app_common.ld
