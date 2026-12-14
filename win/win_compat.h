/* What the sources expect from a POSIX host and Windows lacks. Included before every source (-include). */
#ifndef WIN_COMPAT_H
#define WIN_COMPAT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <io.h>
#include <direct.h>
#include <fcntl.h>
#include <signal.h>

/* Windows has no hangup signal (signal () refuses a number it does not know). Ctrl-Break, the console's other stop,
   stands in: src/emu.c's --frame-every removes its file on it, then ends as Ctrl-Break would. SIGPIPE stays
   undefined: live.c and usbmidi.c ask for it only where it exists. */
#define SIGHUP SIGBREAK

/* file offsets are 64 bits (long and the C runtime's off_t are 32 here): the emulated eMMC image passes 4 GB */
#define _OFF_T_DEFINED
typedef long long _off_t;
typedef long long off_t;
#include <sys/types.h>
#include <sys/stat.h>

typedef long long ssize_t;

#define stat _stat64
#define fstat _fstat64
#define lseek _lseeki64
#define ftruncate(fd, n) _chsize_s ((fd), (n))

#ifndef S_ISDIR
#define S_ISDIR(m) (((m) & _S_IFMT) == _S_IFDIR)
#endif
#ifndef S_ISREG
#define S_ISREG(m) (((m) & _S_IFMT) == _S_IFREG)
#endif
#ifndef O_ACCMODE
#define O_ACCMODE 3
#endif
#define F_GETFL 3

/* the C runtime stops the program when open's mode has bits other than read and write: reduced (win_compat.c) */
int op1_open (const char *path, int flags, ...);
#define open op1_open
/* the descriptor's own flags are not kept here: -1 (only the live view's copy of the disk asks) */
#define fcntl(fd, cmd, ...) (-1)
ssize_t pread (int fd, void *buf, size_t n, off_t at);
ssize_t pwrite (int fd, const void *buf, size_t n, off_t at);

/* rename replaces an existing target, as POSIX does */
int op1_rename (const char *from, const char *to);
#define rename op1_rename

/* the two POSIX paths the sources name, "/dev/null" and "/tmp", are mapped by these, by op1_open, op1_rename,
   opendir and the restart's copy of a log before they reach the C runtime (win_compat.c). stat (above) is _stat64 for
   the structure and op1_stat64 for the call: a macro with arguments is replaced only where a "(" follows. */
FILE *op1_fopen (const char *path, const char *mode);
#define fopen op1_fopen
int op1_unlink (const char *path);
#define unlink op1_unlink
int op1_remove (const char *path);
#define remove op1_remove
int op1_rmdir (const char *path);
#define rmdir op1_rmdir
int op1_mkdir (const char *path);
#define mkdir(path, mode) op1_mkdir (path)
int op1_stat64 (const char *path, struct _stat64 *st);
#define _stat64(path, st) op1_stat64 ((path), (st))

/* the environment and temporary folders (win_compat.c) */
int setenv (const char *name, const char *value, int overwrite);
char *mkdtemp (char *tmpl);

/* the C runtime has no line buffering and refuses a buffer of size 0 (win_compat.c) */
int op1_setvbuf (FILE *f, char *buf, int mode, size_t size);
#define setvbuf op1_setvbuf

#define ffs __builtin_ffs
#define timegm _mkgmtime
#define localtime_r(tp, out) (localtime_s ((out), (tp)) ? (struct tm *) 0 : (out))

/* the USB MIDI link (src/usbmidi.c): the monotonic clock and the process id */
typedef int pid_t;
#define getpid _getpid
#define CLOCK_MONOTONIC 1
int clock_gettime (int clock, struct timespec *t);

/* the live view (src/live.c): a wait in microseconds, to the millisecond here */
typedef unsigned useconds_t;
int usleep (useconds_t us);

#endif
