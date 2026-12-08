/**
 * @file bsp_syscalls.c
 * @brief newlib-nano 最小系统调用桩；裸机零动态分配下仍保留 _sbrk 堆栈保护。
 */
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "bsp_def.h"

#define BSP_MAIN_STACK_GUARD_BYTES 2048U

extern char __heap_start__;
extern char __StackTop;

void *_sbrk(ptrdiff_t increment)
{
    static uintptr_t heap_end;
    uintptr_t heap_start = (uintptr_t) &__heap_start__;
    uintptr_t heap_limit = (uintptr_t) &__StackTop - BSP_MAIN_STACK_GUARD_BYTES;
    uint32_t primask = BSP_EnterCritical();
    uintptr_t current = (heap_end == 0U) ? heap_start : heap_end;
    uintptr_t next = current;

    if (increment >= 0) {
        uintptr_t inc = (uintptr_t) increment;
        if ((current > heap_limit) || (inc > (heap_limit - current))) {
            BSP_ExitCritical(primask);
            errno = ENOMEM;
            return (void *) -1;
        }
        next = current + inc;
    } else {
        uintptr_t dec = (uintptr_t) (-(increment + 1)) + 1U;
        if ((current < heap_start) || (dec > (current - heap_start))) {
            BSP_ExitCritical(primask);
            errno = ENOMEM;
            return (void *) -1;
        }
        next = current - dec;
    }

    heap_end = next;
    BSP_ExitCritical(primask);
    return (void *) current;
}

int _close(int file)
{
    (void) file;
    errno = EBADF;
    return -1;
}

int _fstat(int file, struct stat *st)
{
    (void) file;
    st->st_mode = S_IFCHR;
    return 0;
}

int _isatty(int file)
{
    (void) file;
    return 1;
}

off_t _lseek(int file, off_t offset, int whence)
{
    (void) file;
    (void) offset;
    (void) whence;
    errno = ESPIPE;
    return (off_t) -1;
}

ssize_t _read(int file, void *ptr, size_t len)
{
    (void) file;
    (void) ptr;
    (void) len;
    errno = EIO;
    return -1;
}

ssize_t _write(int file, const void *ptr, size_t len)
{
    (void) file;
    (void) ptr;
    return (ssize_t) len;
}
