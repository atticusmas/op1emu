/* The POSIX calls the emulator's sources use, over Win32 and the C runtime. Compiled with win_compat.h. */
#include <windows.h>
#include <stdarg.h>
#undef open
#undef fopen
#undef unlink
#undef remove
#undef rmdir
#undef mkdir
#undef rename
#undef _stat64
#undef setvbuf
#undef getpid

/* The two POSIX paths the sources name: "/dev/null" is NUL, and /tmp is read as the user's temporary folder, as Git
   for Windows' shell reads it. Every other path is left as it is. Every call here that takes a path goes through it,
   so that a path under /tmp is the same place for all of them. */
static const char *win_path (const char *p, char *buf, size_t size)
{
  if (!strcmp (p, "/dev/null")) return "NUL";
  if (!strncmp (p, "/tmp", 4) && (p[4] == 0 || p[4] == '/')) {
    char dir[MAX_PATH + 2];
    DWORD n = GetTempPathA (sizeof dir, dir);
    if (!n || n >= sizeof dir) return p;
    if (dir[n - 1] == '\\' || dir[n - 1] == '/') dir[--n] = 0;
    if (snprintf (buf, size, "%s%s", dir, p + 4) >= (int) size) { errno = ENAMETOOLONG; return 0; }
    return buf;
  }
  return p;
}

FILE *op1_fopen (const char *path, const char *mode)
{
  char buf[1024];
  const char *q = win_path (path, buf, sizeof buf);
  return q ? fopen (q, mode) : 0;
}

int op1_unlink (const char *path)
{
  char buf[1024];
  const char *q = win_path (path, buf, sizeof buf);
  return q ? _unlink (q) : -1;
}

int op1_rmdir (const char *path)
{
  char buf[1024];
  const char *q = win_path (path, buf, sizeof buf);
  return q ? _rmdir (q) : -1;
}

int op1_mkdir (const char *path)
{
  char buf[1024];
  const char *q = win_path (path, buf, sizeof buf);
  return q ? _mkdir (q) : -1;
}

int op1_remove (const char *path)
{
  char buf[1024];
  const char *q = win_path (path, buf, sizeof buf);
  return q ? remove (q) : -1;
}

int op1_stat64 (const char *path, struct _stat64 *st)
{
  char buf[1024];
  const char *q = win_path (path, buf, sizeof buf);
  return q ? _stat64 (q, st) : -1;
}

/* setenv over _putenv_s, which has no overwrite flag and removes the variable when the value is empty */
int setenv (const char *name, const char *value, int overwrite)
{
  if (!name || !*name || strchr (name, '=')) { errno = EINVAL; return -1; }
  if (!overwrite && getenv (name)) return 0;
  errno_t e = _putenv_s (name, value);
  if (!e) return 0;
  errno = e;
  return -1;
}

/* mkdtemp: the six X's are drawn from the performance counter, the process id and a counter, and not from rand(): the
   emulator's own random state must not move. */
char *mkdtemp (char *tmpl)
{
  static const char set[] = "abcdefghijklmnopqrstuvwxyz0123456789";
  static unsigned counter;
  size_t n = strlen (tmpl);
  if (n < 6 || strcmp (tmpl + n - 6, "XXXXXX")) { errno = EINVAL; return 0; }
  for (int tries = 0; tries < 100; tries++) {
    LARGE_INTEGER c;
    QueryPerformanceCounter (&c);
    unsigned long long v = (unsigned long long) c.QuadPart * 6364136223846793005ULL +
                           ((unsigned long long) GetCurrentProcessId () << 20) + ++counter;
    for (int i = 0; i < 6; i++) {
      v = v * 6364136223846793005ULL + 1442695040888963407ULL;
      tmpl[n - 6 + i] = set[(v >> 33) % (sizeof set - 1)];
    }
    if (!op1_mkdir (tmpl)) return tmpl;
    if (errno != EEXIST) return 0;
  }
  return 0;
}

/* Before main: every file opened in binary mode, stdout and stderr too (the outputs are byte for byte the Mac's). */
__attribute__((constructor)) static void win_binary_mode (void)
{
  _set_fmode (_O_BINARY);
  _setmode (_fileno (stdout), _O_BINARY);
  _setmode (_fileno (stderr), _O_BINARY);
}

int op1_open (const char *path, int flags, ...)
{
  int mode = 0;
  if (flags & _O_CREAT) {
    va_list ap;
    va_start (ap, flags);
    mode = va_arg (ap, int) & (_S_IREAD | _S_IWRITE);
    va_end (ap);
    if (!mode) mode = _S_IREAD | _S_IWRITE;
  }
  char buf[1024];
  const char *q = win_path (path, buf, sizeof buf);
  return q ? _open (q, flags, mode) : -1;
}

/* The eMMC image's descriptor is touched by nothing else (src/hle_dev.c: open, pread, pwrite, close), so the
   file position these leave behind does not matter. */
ssize_t pread (int fd, void *buf, size_t n, off_t at)
{
  if (_lseeki64 (fd, at, SEEK_SET) < 0) return -1;
  return _read (fd, buf, (unsigned) n);
}

ssize_t pwrite (int fd, const void *buf, size_t n, off_t at)
{
  if (_lseeki64 (fd, at, SEEK_SET) < 0) return -1;
  return _write (fd, buf, (unsigned) n);
}

int op1_rename (const char *from, const char *to)
{
  char b1[1024], b2[1024];
  if (!(from = win_path (from, b1, sizeof b1)) || !(to = win_path (to, b2, sizeof b2))) return -1;
  if (MoveFileExA (from, to, MOVEFILE_REPLACE_EXISTING)) return 0;
  switch (GetLastError ()) {
  case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: errno = ENOENT; break;
  case ERROR_ACCESS_DENIED: case ERROR_SHARING_VIOLATION: errno = EACCES; break;
  case ERROR_ALREADY_EXISTS: errno = EEXIST; break;
  default: errno = EIO;
  }
  return -1;
}

/* Line buffering is full buffering here, and a size of 0 stops the program. A stream asked to be line buffered is
   left unbuffered instead: each line reaches its file at once, as on the Mac, and none is lost when the run is ended
   from outside. */
int op1_setvbuf (FILE *f, char *buf, int mode, size_t size)
{
  if (mode == _IONBF || mode == _IOLBF) return setvbuf (f, 0, _IONBF, 0);
  return setvbuf (f, buf, _IOFBF, buf || size >= 2 ? size : 1 << 16);
}

/* directories: "." and ".." come back too, as on POSIX */
#include <dirent.h>
struct op1_dir {
  HANDLE h;
  WIN32_FIND_DATAA fd;
  int first;
  struct dirent e;
};

DIR *opendir (const char *path)
{
  char pat[1024], buf[1024];
  if (!(path = win_path (path, buf, sizeof buf))) return 0;
  if (snprintf (pat, sizeof pat, "%s/*", path) >= (int) sizeof pat) { errno = ENAMETOOLONG; return 0; }
  DIR *d = calloc (1, sizeof *d);
  if (!d) return 0;
  d->h = FindFirstFileA (pat, &d->fd);
  if (d->h == INVALID_HANDLE_VALUE) {
    errno = GetLastError () == ERROR_ACCESS_DENIED ? EACCES : ENOENT;
    free (d);
    return 0;
  }
  d->first = 1;
  return d;
}

struct dirent *readdir (DIR *d)
{
  if (d->first) d->first = 0;
  else if (!FindNextFileA (d->h, &d->fd)) return 0;
  snprintf (d->e.d_name, sizeof d->e.d_name, "%s", d->fd.cFileName);
  return &d->e;
}

int closedir (DIR *d)
{
  FindClose (d->h);
  free (d);
  return 0;
}

/* CLOCK_MONOTONIC over the performance counter */
int clock_gettime (int clock, struct timespec *t)
{
  static LARGE_INTEGER freq;
  LARGE_INTEGER c;
  if (!freq.QuadPart) QueryPerformanceFrequency (&freq);
  QueryPerformanceCounter (&c);
  t->tv_sec = (time_t) (c.QuadPart / freq.QuadPart);
  t->tv_nsec = (long) ((c.QuadPart % freq.QuadPart) * 1000000000LL / freq.QuadPart);
  return 0;
}

/* ---- the eMMC image (src/hle_dev.c)
   A tape's audio is written many GiB into the file, with nothing before it. Other hosts' file systems leave such
   holes out by themselves; NTFS does so only for a file marked sparse, and else writes every byte up to there (a
   first tape recording made a file of 14.5 GB, and the unit stood still while it grew). */
void win_sparse (int fd)
{
  DWORD got;
  intptr_t h = _get_osfhandle (fd);
  if (h != -1 && h != -2) DeviceIoControl ((HANDLE) h, FSCTL_SET_SPARSE, 0, 0, 0, 0, &got, 0);
}

/* ---- the live view (src/live.c) */
#include <mmsystem.h>
#include <tlhelp32.h>

int usleep (useconds_t us)
{
  Sleep ((us + 999) / 1000);
  return 0;
}

/* The process that started this one, kept open so that its end can be seen: a spare emulator that waits for its
   session ends when the server is gone (the other hosts ask getppid). */
static HANDLE parent_proc;
static int parent_is_gone;

static void parent_watch (void)
{
  DWORD me = GetCurrentProcessId (), ppid = 0;
  HANDLE snap = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0);
  if (snap != INVALID_HANDLE_VALUE) {
    PROCESSENTRY32 e = { sizeof e };
    for (BOOL ok = Process32First (snap, &e); ok; ok = Process32Next (snap, &e))
      if (e.th32ProcessID == me) { ppid = e.th32ParentProcessID; break; }
    CloseHandle (snap);
  }
  if (!ppid) return;
  HANDLE h = OpenProcess (SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, ppid);
  if (!h) {         /* no such process any more: gone. Any other refusal: it cannot be watched, and is never "gone" */
    if (GetLastError () == ERROR_INVALID_PARAMETER) parent_is_gone = 1;
    return;
  }
  /* a process id is given out again once its process has ended: a process made after this one is not the parent */
  FILETIME c1, c2, x, k, u;
  if (GetProcessTimes (h, &c1, &x, &k, &u) && GetProcessTimes (GetCurrentProcess (), &c2, &x, &k, &u) &&
      CompareFileTime (&c1, &c2) > 0) {
    CloseHandle (h);
    parent_is_gone = 1;
    return;
  }
  parent_proc = h;
}

/* Called once when the live view starts. Sleep and a socket wait's timeout move in steps of 15.6 ms unless a program
   asks for finer ones, and the live view keeps pace with the clock in waits of a millisecond or two: 1 ms steps. */
void win_live_init (void)
{
  timeBeginPeriod (1);
  parent_watch ();
}

int win_parent_gone (void)
{
  if (parent_is_gone) return 1;
  return parent_proc && WaitForSingleObject (parent_proc, 0) == WAIT_OBJECT_0;
}

/* ---- the unit's restart (src/hle_dev.c) */
int win_self_path (char *buf, size_t size)
{
  DWORD got = GetModuleFileNameA (0, buf, (DWORD) size);
  return got && got < size;
}

/* A log that this process holds open cannot be renamed here: it is copied, and the new run starts it again. */
int win_keep_log (const char *from, const char *to)
{
  char b1[1024], b2[1024];
  if (!(from = win_path (from, b1, sizeof b1)) || !(to = win_path (to, b2, sizeof b2))) return -1;
  if (MoveFileExA (from, to, MOVEFILE_REPLACE_EXISTING)) return 0;
  return CopyFileA (from, to, FALSE) ? 0 : -1;
}

/* One argument as the C runtime's parser reads it back: quoted when it holds a space, tab or quote or is empty; the
   backslashes before a quote (or before the closing quote) are doubled, and a quote gets a backslash. */
static char *quote_arg (char *p, const char *a)
{
  if (*a && !strpbrk (a, " \t\n\v\"")) { size_t n = strlen (a); memcpy (p, a, n); return p + n; }
  *p++ = '"';
  for (;; a++) {
    size_t slashes = 0;
    while (*a == '\\') { slashes++; a++; }
    if (!*a) { for (size_t i = 0; i < slashes * 2; i++) *p++ = '\\'; break; }
    if (*a == '"') { for (size_t i = 0; i < slashes * 2 + 1; i++) *p++ = '\\'; }
    else for (size_t i = 0; i < slashes; i++) *p++ = '\\';
    *p++ = *a;
  }
  *p++ = '"';
  return p;
}

char *win_command_line (char *const *argv)
{
  size_t n = 1;
  for (int i = 0; argv[i]; i++) n += strlen (argv[i]) * 2 + 3;
  char *line = malloc (n), *p = line;
  if (!line) return 0;
  for (int i = 0; argv[i]; i++) {
    if (i) *p++ = ' ';
    p = quote_arg (p, argv[i]);
  }
  *p = 0;
  return line;
}

/* From the new run's start this process only waits: it lets go of every file it holds, so that the new run can rename
   and delete on the disk what the old one still had open (an open file cannot be renamed or deleted here). */
static void quiet_invalid (const wchar_t *e, const wchar_t *fn, const wchar_t *file, unsigned line, uintptr_t r) { }
static void let_go_of_files (void)
{
  _fcloseall ();                                    /* every stream but stdin, stdout and stderr */
  _invalid_parameter_handler old = _set_thread_local_invalid_parameter_handler (quiet_invalid);
  for (int fd = 3; fd < 8192; fd++) _close (fd);    /* what open gave: the disk's files, the eMMC image */
  _set_thread_local_invalid_parameter_handler (old);
}

/* Runs exe with argv as a child (the standard handles inherited), waits, and returns its exit code; -1 when it could
   not be started. The child is in a job object that kills it when this process goes. */
int win_run_child (const char *exe, char *const *argv)
{
  char *line = win_command_line (argv);
  if (!line) return -1;
  HANDLE job = CreateJobObjectA (0, 0);
  if (job) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = { 0 };
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject (job, JobObjectExtendedLimitInformation, &li, sizeof li);
  }
  STARTUPINFOA si = { sizeof si };
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdInput = GetStdHandle (STD_INPUT_HANDLE);
  si.hStdOutput = GetStdHandle (STD_OUTPUT_HANDLE);
  si.hStdError = GetStdHandle (STD_ERROR_HANDLE);
  PROCESS_INFORMATION pi = { 0 };
  /* The child inherits every handle that may be inherited, and the C runtime opens files that way: it would hold this
     run's files open for as long as it lives, and an open file cannot be renamed or deleted here. So the files lose
     that mark first, and only the three standard handles go to the child. (They are still open if the child cannot
     be made: the run then ends with its line in the log.) */
  _invalid_parameter_handler old = _set_thread_local_invalid_parameter_handler (quiet_invalid);
  for (int fd = 3; fd < 8192; fd++) {
    intptr_t h = _get_osfhandle (fd);
    if (h != -1 && h != -2) SetHandleInformation ((HANDLE) h, HANDLE_FLAG_INHERIT, 0);
  }
  _set_thread_local_invalid_parameter_handler (old);
  if (!CreateProcessA (exe, line, 0, 0, TRUE, CREATE_SUSPENDED, 0, 0, &si, &pi)) { free (line); return -1; }
  free (line);
  let_go_of_files ();                               /* the child is made but does not run yet */
  if (job) AssignProcessToJobObject (job, pi.hProcess);
  ResumeThread (pi.hThread);
  CloseHandle (pi.hThread);
  SetProcessWorkingSetSize (GetCurrentProcess (), (SIZE_T) -1, (SIZE_T) -1);     /* this process only waits now */
  WaitForSingleObject (pi.hProcess, INFINITE);
  DWORD code = 1;
  GetExitCodeProcess (pi.hProcess, &code);
  CloseHandle (pi.hProcess);
  return (int) code;
}
