#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <stddef.h>

// ---- Hardware-specific UART I/O ----
// You must implement these:
//extern void uart_putc(char c);
//extern char uart_getc(void);
extern void print_char(char c);
#ifndef S_IFCHR
#define S_IFCHR 0020000
#endif

// ---- Heap management ----
extern char _end;         // Set by linker script
extern char _heap_limit;  // Optional — define in linker for heap safety

static char *heap_end = &_end;

void *sbrk(ptrdiff_t incr) {
    char *prev = heap_end;
    char *next = heap_end + incr;

#ifdef _heap_limit
    if (next > &_heap_limit) {
        errno = ENOMEM;
        return (void *)-1;
    }
#endif

    heap_end = next;
    return prev;
}

// ---- STDOUT/STDERR write ----
__ssize_t write(int fd, const void *buf, size_t count) {
    const char *c = buf;

    //if (fd == 1 || fd == 2) { // stdout or stderr
        for (size_t i = 0; i < count; i++) {
            //if (c[i] == '\n') uart_putc('\r');
            //uart_putc(c[i]);
            print_char(c[i]);
        }
        return count;
    //}

    errno = EBADF;
    return -1;
}

// ---- STDIN read (blocking) ----
__ssize_t read(int fd, void *buf, size_t count) {
    if (fd != 0) {
        errno = EBADF;
        return -1;
    }

    char *dst = buf;
    for (size_t i = 0; i < count; i++) {
        //dst[i] = uart_getc();
    }
    return count;
}

// ---- Stubs to satisfy newlib ----
int close(int fd) { return 0; }

int fstat(int fd, struct stat *st) {
    st->st_mode = S_IFCHR;
    return 0;
}

off_t lseek(int fd, off_t offset, int whence) {
    return 0;
}

int isatty(int fd) {
    return (fd >= 0 && fd <= 2) ? 1 : 0;
}

int kill(int pid, int sig) {
    errno = EINVAL;
    return -1;
}

int getpid(void) {
    return 1;
}


void _exit(int status) {
    (void)status;  // suppress unused warning

    // Infinite loop to halt the program
    while (1) { }
}