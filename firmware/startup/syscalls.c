/*
 * syscalls.c - The few "operating system" functions the C library expects.
 *
 * newlib (the C library) was written for systems with files. printf() ends up
 * calling _write(); the library also links in references to _close, _fstat,
 * _isatty, _lseek and _read. We have no files, so these are tiny stubs that
 * say "this is a terminal, nothing else is supported". _write lives in
 * drivers/uart.c (it sends to USART2). _sbrk, which hands out heap memory
 * starting at the linker symbol "end", comes from nosys.specs.
 *
 * _getpid and _kill are pulled in by float printing (-u _printf_float), which
 * can call abort(), which tries to "kill this process". There are no
 * processes here, so they just fail.
 */
#include <errno.h>
#include <sys/stat.h>

int _close(int fd);
int _fstat(int fd, struct stat *st);
int _isatty(int fd);
int _lseek(int fd, int offset, int whence);
int _read(int fd, char *ptr, int len);
int _getpid(void);
int _kill(int pid, int sig);

int _close(int fd)
{
    (void)fd;
    errno = EBADF;
    return -1;
}

int _fstat(int fd, struct stat *st)
{
    (void)fd;
    st->st_mode = S_IFCHR;   /* a character device, i.e. a terminal */
    return 0;
}

int _isatty(int fd)
{
    (void)fd;
    return 1;
}

int _lseek(int fd, int offset, int whence)
{
    (void)fd;
    (void)offset;
    (void)whence;
    return 0;
}

int _read(int fd, char *ptr, int len)
{
    /* scanf/getchar are not used; read input with uart2_read_byte(). */
    (void)fd;
    (void)ptr;
    (void)len;
    errno = EAGAIN;
    return -1;
}

int _getpid(void)
{
    return 1;
}

int _kill(int pid, int sig)
{
    (void)pid;
    (void)sig;
    errno = EINVAL;
    return -1;
}
