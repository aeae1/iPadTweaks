#ifndef NS_PLATFORM_H
#define NS_PLATFORM_H
#include "runtime.h"
typedef struct dispatch_queue_s *Queue;
typedef unsigned long long NSTime;
typedef struct {
    const char *image;
    void *base;
    const char *symbol;
    void *address;
} NSImage;
extern int dladdr(const void *, NSImage *);
extern const char *getprogname(void);
extern int sysctlbyname(const char *, void *, unsigned long *, void *, unsigned long);
extern Queue dispatch_queue_create(const char *, void *);
extern NSTime dispatch_time(NSTime, long long);
extern void dispatch_after_f(NSTime, Queue, void *, void (*)(void *));
extern int snprintf(char *, unsigned long, const char *, ...)
    __attribute__((format(printf, 3, 4)));
extern long time(long *);
extern int getpid(void);
extern void syslog(int, const char *, ...) __attribute__((format(printf, 2, 3)));
#define SECONDS(n) ((n) * 1000000000LL)
#endif
