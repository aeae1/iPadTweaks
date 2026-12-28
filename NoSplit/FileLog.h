#ifndef NOSPLIT_FILE_LOG_H
#define NOSPLIT_FILE_LOG_H

// One serial background writer. Only pass preformatted, non-personal event lines.
#ifndef NS_LOG_DIR
#define NS_LOG_DIR "/var/mobile/Library/Logs/NoSplit"
#define NS_MAKE_LOG_DIR
#endif

#if defined(__APPLE__) && defined(__arm64__) && defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
// iPhoneOS15.2.sdk/usr/include: sys/{stat,fcntl,stdio,errno}.h and unistd.h.
// Both iOS ARM64 ABIs use the 64-bit inode layout and unsuffixed fstat symbols.
typedef struct {
    int st_dev;
    unsigned short st_mode, st_nlink;
    unsigned long long st_ino;
    unsigned st_uid, st_gid;
    int st_rdev;
    long times[8];
    long long st_size, blocks;
    int blksize;
    unsigned flags, gen;
    int spare;
    long long reserved[2];
} NSLogStat;
_Static_assert(sizeof(NSLogStat) == 144 && __builtin_offsetof(NSLogStat, st_mode) == 4 &&
               __builtin_offsetof(NSLogStat, st_nlink) == 6 && __builtin_offsetof(NSLogStat, st_ino) == 8 &&
               __builtin_offsetof(NSLogStat, st_uid) == 16 && __builtin_offsetof(NSLogStat, st_size) == 96,
               "Unexpected Darwin stat layout");
// Variadic file modes must go on the stack on Darwin arm64.
extern int mkdir(const char *, unsigned short);
extern int open(const char *, int, ...);
extern int openat(int, const char *, int, ...);
extern int fstat(int, NSLogStat *);
extern int fstatat(int, const char *, NSLogStat *, int);
extern int renameat(int, const char *, int, const char *);
extern unsigned geteuid(void);
extern int close(int);
extern long write(int, const void *, unsigned long);
extern int *__error(void);
#define NS_LOG_MISSING (*__error() == 2)  // ENOENT
enum {
    NS_LOG_SAFE = 0x01000000 | 0x100 | 0x4, // CLOEXEC | NOFOLLOW | NONBLOCK
    NS_LOG_DIR_FLAGS = NS_LOG_SAFE | 0x00100000, // RDONLY | DIRECTORY
    NS_LOG_APPEND = NS_LOG_SAFE | 0x1 | 0x8, // WRONLY | APPEND
    NS_LOG_CREATE = 0x200 | 0x800, // CREAT | EXCL
    NS_LOG_NOFOLLOW = 0x20 // AT_SYMLINK_NOFOLLOW
};
#else
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
typedef struct stat NSLogStat;
#define NS_LOG_MISSING (errno == ENOENT)
enum {
    NS_LOG_SAFE = O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK,
    NS_LOG_DIR_FLAGS = NS_LOG_SAFE | O_RDONLY | O_DIRECTORY,
    NS_LOG_APPEND = NS_LOG_SAFE | O_WRONLY | O_APPEND,
    NS_LOG_CREATE = O_CREAT | O_EXCL,
    NS_LOG_NOFOLLOW = AT_SYMLINK_NOFOLLOW
};
#endif

enum { NS_LOG_CAP = 65536 };
static int ns_log_private(const NSLogStat *s, unsigned owner) {
    return (s->st_mode & 0177777) == 0100600 && s->st_uid == owner &&
           s->st_nlink == 1 && s->st_size >= 0 && s->st_size <= NS_LOG_CAP;
}

// Returns 0 for a missing name, 1 for a safe file, -1 for anything else.
// Reject FIFOs, device nodes, symlinks and shared files before opening them.
static int ns_log_check(int dir, const char *name, unsigned owner, NSLogStat *s) {
    if (fstatat(dir, name, s, NS_LOG_NOFOLLOW)) return NS_LOG_MISSING ? 0 : -1;
    return ns_log_private(s, owner) ? 1 : -1;
}

static int ns_append_line(const char *line, unsigned length) {
    if (!line || length < 2 || length > 1024 || line[length - 1] != '\n') return 0;
    for (unsigned i = 0; i < length - 1; ++i)
        if ((unsigned char)line[i] < 32 || (unsigned char)line[i] > 126) return 0;

    const char *active = "NoSplit.log", *previous = "NoSplit.previous.log";
    int dir = open(NS_LOG_DIR, NS_LOG_DIR_FLAGS);
#ifdef NS_MAKE_LOG_DIR
    if (dir < 0 && NS_LOG_MISSING && !mkdir(NS_LOG_DIR, 0700))
        dir = open(NS_LOG_DIR, NS_LOG_DIR_FLAGS);
#endif
    if (dir < 0) return 0;
    int ok = 0;
    unsigned owner = geteuid();
    NSLogStat before, after;
    if (fstat(dir, &before) || before.st_uid != owner || (before.st_mode & 0022)) goto done;
    int exists = ns_log_check(dir, active, owner, &before);
    if (exists < 0) goto done;
    if (exists && before.st_size > NS_LOG_CAP - length) {
        // Rotate without ever opening the previous log for writing or truncating a path.
        if (ns_log_check(dir, previous, owner, &after) < 0 ||
            renameat(dir, active, dir, previous)) goto done;
        exists = 0;
    }
    int fd = openat(dir, active, NS_LOG_APPEND | (exists ? 0 : NS_LOG_CREATE), 0600);
    if (fd < 0) goto done;
    if (!fstat(fd, &after) && ns_log_private(&after, owner) &&
        (!exists || (before.st_dev == after.st_dev && before.st_ino == after.st_ino)) &&
        after.st_size <= NS_LOG_CAP - length)
        ok = write(fd, line, length) == (long)length;
    if (close(fd)) ok = 0;
done:
    close(dir);
    return ok;
}
#endif
