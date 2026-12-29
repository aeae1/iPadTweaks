// Same source for host and both simulated iOS targets. Model queue ordering,
// method lookup, competing changes and log failures without running iPadOS.
#ifndef NS_ARM
#include <assert.h>
#include <stdio.h>
#include <string.h>
#endif
#define NS_TEST
#define NS_MOCK_FILES
static int ns_append_line(const char *, unsigned);
#include "NoSplit.c"

enum Scenario { OK, PROCESS, OFF_MAIN, MODEL, VERSION, SYSCTL_FAIL, LONG_NAME,
                QUEUE_FAIL, LOG_BLOCKED, UNKNOWN_IMAGE, FOREIGN_IMAGE,
                OTHER_OWNER, LOG_LOST, ALT5, ALT6, ALT7, GAX, OTHER_SLIDE,
                UNKNOWN_SLIDE, NO_PILL, NON_UIKIT, GAX_NO_PILL, OVERRIDE_SETTER,
                BAD_SETTER, OTHER_CHILD, SELF_CHILD, NIL_CHILD, WORKER_CHILD,
                LATE_SETTER, REENTER, SHADOW, FOREIGN_FACTORY, CASES };
static int mode, error, set_count, log_count, wait_count, warnings;
struct dispatch_queue_s { int unused; } _dispatch_main_q, bg;
struct objc_method { IMP function; const char *signature; };
struct objc_class { Class base; } base, ws, grid, gm, grabber, ui, visual;
struct objc_object { Class isa; } target, ornament, other;
static int worker, nested;
static unsigned hidden, made;
static struct objc_method setMethod, alternate;
struct objc_selector { unsigned index; } identifiers[CHECKS + 1];
static struct objc_method methods[CHECKS];
typedef void (*Work)(void *);
struct Job { Queue queue; void *arg; Work task; };
static struct Job jobs[12], slow, audit;
static unsigned next_job, end_job;
static int on_writer;
#ifndef NS_ARM
static char logs[10][768];
#endif
#define VERIFY(cond) do { if (!(cond) && !error) error = __LINE__; } while (0)
static void run(struct Job job) {
    on_writer = job.queue == &bg;
    if (job.task) job.task(job.arg);
    else VERIFY(0);
    on_writer = 0;
}
static void drain(void) {
    while (next_job < end_job) run(jobs[next_job++]);
}
void dispatch_async_f(Queue q, void *arg, Work cb) {
    if (end_job >= 12) { VERIFY(0); return; }
    jobs[end_job++] = (struct Job){q, arg, cb};
}
NSTime dispatch_time(NSTime when, long long ns) {
    VERIFY(!when && ns > 0);
    return (NSTime)ns;
}
void dispatch_after_f(NSTime t, Queue q, void *arg, Work cb) {
    if (t == SECONDS(10)) {
        VERIFY(q == &bg && !slow.task);
        slow = (struct Job){q, arg, cb};
        wait_count++;
    } else {
        VERIFY(t == SECONDS(30) && q == &_dispatch_main_q && !audit.task);
        audit = (struct Job){q, arg, cb};
    }
}
Queue dispatch_queue_create(const char *label, void *attr) {
    VERIFY(ns_equal(label, "local.ipad.nosplit.logs") && !attr);
    return mode == QUEUE_FAIL ? 0 : &bg;
}
static int ns_append_line(const char *line, unsigned size) {
    VERIFY(on_writer && size > 0 && size < 768 && line[size-1] == '\n' && log_count < 10);
#ifndef NS_ARM
    if (log_count < 10) memcpy(logs[log_count], line, size + 1);
#endif
    ++log_count;
    return mode != LOG_BLOCKED && !(mode == LOG_LOST && log_count > 2);
}
int getpid(void) { return 123; }
long time(long *unused) { VERIFY(!unused); return 1700000000L; }
void syslog(int level, const char *fmt, ...) { VERIFY(on_writer && level == 5 && fmt); ++warnings; }
#ifdef NS_ARM
// Native tests exercise real formatting, emulation checks control flow.
int snprintf(char *dst, unsigned long size, const char *fmt, ...) {
    VERIFY(size >= 3 && fmt);
    dst[0] = 'a'; dst[1] = '\n'; dst[2] = 0;
    return 2;
}
#endif
int pthread_main_np(void) { return mode != OFF_MAIN && !on_writer && !worker; }
const char *getprogname(void) { return mode == PROCESS ? "Reynard" : "SpringBoard"; }
int sysctlbyname(const char *key, void *dst, unsigned long *n, void *newp, unsigned long m) {
    VERIFY(!newp && !m && *n == 32);
    if (mode == SYSCTL_FAIL) return -1;
    if (mode == LONG_NAME) { *n = 33; return 0; }
    const char *value;
    if (ns_equal(key,"hw.machine"))
        value = mode==MODEL ? "iPad13,40" : mode==ALT5 ? "iPad13,5" :
                mode==ALT6 ? "iPad13,6" : mode==ALT7 ? "iPad13,7" : "iPad13,4";
    else {
        VERIFY(ns_equal(key,"kern.osversion"));
        value = mode==VERSION ? "19C56x" : "19C56";
    }
    *n = 0;
    do { ((char *)dst)[(*n)++] = *value; } while (*value++);
    return 0;
}
static _Bool prior(id self, SEL cmd) { (void)self; (void)cmd; return 1; }
static _Bool slide(id self, SEL cmd, id gesture) {
    VERIFY(!self && !gesture && cmd == identifiers + PRESENT);
    return 1;
}
static id create(id self, SEL cmd) {
    VERIFY(self == &target && cmd == identifiers + HOME);
    ++made;
    if (mode == NIL_CHILD) return 0;
    if (mode == SELF_CHILD) return self;
    return mode == OTHER_CHILD ? &other : &ornament;
}
static id request_child(void) {
    return ((id (*)(id, SEL))methods[HOME].function)(&target, identifiers + HOME);
}
static void hide_child(id child, SEL s, _Bool h) {
    VERIFY(child == &ornament && s == identifiers+CHECKS && h && !worker);
    ++hidden;
    if (mode == REENTER && !nested) {
        nested = 1;
        VERIFY(request_child() == child);
        nested = 0;
    }
}
Class object_getClass(id child) { VERIFY(child && !worker); return child->isa; }
int dladdr(const void *addr, NSImage *out) {
    if (addr == (const void *)(IMP)hide_child) {
        out->image = mode == NON_UIKIT ? "/other/UIKitCore" :
            "/System/Library/PrivateFrameworks/UIKitCore.framework/UIKitCore";
        return 1;
    }
    if (addr == (const void *)(IMP)slide) {
        if (mode == UNKNOWN_SLIDE) return 0;
        if (mode == GAX || mode == GAX_NO_PILL) {
            out->image = "/System/Library/AccessibilityBundles/GAXSpringboardServer.bundle/GAXSpringboardServer";
            return 1;
        }
        if (mode == OTHER_SLIDE) {
            out->image = "/other/Test.dylib";
            return 1;
        }
    }
    out->image = mode == FOREIGN_IMAGE || (mode == FOREIGN_FACTORY && addr == (const void *)(IMP)create)
        ? "/other/SpringBoard" : "/System/Library/PrivateFrameworks/SpringBoard.framework/SpringBoard";
    return mode != UNKNOWN_IMAGE;
}
Class objc_lookUpClass(const char *name) {
    if (ns_equal(name, "UIView")) return &ui;
    if (ns_equal(name, "SBHomeGrabberView")) return &grabber;
    if (ns_equal(name, "MTLumaDodgePillView"))
        return mode == NO_PILL || mode == GAX_NO_PILL ? 0 : &visual;
    if (ns_equal(name, "SBWorkspace")) return &base;
    if (ns_equal(name, "SBMainWorkspace")) return &ws;
    if (ns_equal(name, "SBFluidSwitcherViewController")) return &grid;
    if (ns_equal(name, "SBFluidSwitcherGestureManager")) return &gm;
    VERIFY(0); return 0;
}
Class class_getSuperclass(Class c) { return c->base; }
SEL sel_registerName(const char *name) {
    if (ns_equal(name, "_newPillView")) return identifiers + HOME;
    if (ns_equal(name, "setHidden:")) return identifiers + CHECKS;
    if (ns_equal(name, "isMedusaEnabled")) return identifiers;
    if (ns_equal(name, "displayItemSupportsMedusa:")) return identifiers+1;
    if (ns_equal(name, "_shouldBeginFloatingApplicationPresentGesture:")) return identifiers+2;
    if (ns_equal(name, "_shouldSplitViewApplicationUnpinGesture:receiveTouch:")) return identifiers+3;
    VERIFY(0); return 0;
}
Method class_getInstanceMethod(Class c, SEL s) {
    unsigned i = s->index;
    if (c == &base) return 0;
    if (i == CHECKS) {
        VERIFY(c == &ui || c == &visual);
        return mode == OVERRIDE_SETTER && c == &visual ? &alternate : &setMethod;
    }
    if (c == &ui) return 0;
    VERIFY(c == (i==0 ? &ws : i==1 ? &grid : i==HOME ? &grabber : &gm));
    if (mode == SHADOW && i == 0 && made) return &alternate;
    return &methods[i];
}
const char *method_getTypeEncoding(Method m) { return m->signature; }
IMP method_getImplementation(Method m) { return m->function; }
IMP method_setImplementation(Method m, IMP f) {
    ++set_count;
    IMP old = m->function;
    m->function = f;
    return old;
}
static void query(void) {
    VERIFY(!((_Bool (*)(id, SEL))methods[0].function)(0,identifiers));
    VERIFY(!((_Bool (*)(id, SEL, id))methods[1].function)(0,identifiers+1,0));
    VERIFY(((_Bool (*)(id, SEL, id))methods[2].function)(0,identifiers+2,0) == !ns_on(PRESENT));
    VERIFY(!((_Bool (*)(id, SEL, id, id))methods[3].function)(0,identifiers+3,0,0));
}
int simulate(int scenario) {
    mode = scenario;
    grabber.base = visual.base = &ui;
    ui.base = &base;
    target.isa = &grabber;
    ornament.isa = &visual;
    other.isa = &ui;
    identifiers[CHECKS].index = CHECKS;
    setMethod.signature = mode == BAD_SETTER ? "v20@0:8i16" : "v20@0:8B16";
    setMethod.function = (IMP)hide_child;
    ws.base = grid.base = gm.base = &base;
    for (unsigned i = 0; i < CHECKS; ++i) {
        identifiers[i].index = i;
        methods[i].signature = i == 0 ? "B16@0:8" : i == 3 ? "B32@0:8@16@24" : "B24@0:8@16";
        methods[i].function = (IMP)prior;
    }
    methods[PRESENT].function = (IMP)slide;
    methods[HOME].signature = "@16@0:8";
    methods[HOME].function = (IMP)create;
    ns_load();
    VERIFY(end_job == 1 && jobs[0].queue == &_dispatch_main_q && !set_count && !log_count);
    drain();
    ns_start(0); // duplicate initialization must never re-hook
    drain();
    if (mode == PROCESS || mode == OFF_MAIN) {
        VERIFY(!set_count && !log_count && !audit.task);
        return error;
    }
    if ((mode >= MODEL && mode <= LONG_NAME) || mode == FOREIGN_IMAGE || mode == UNKNOWN_IMAGE) {
        VERIFY(set_count == 0 && log_count == 2 && !audit.task);
#ifndef NS_ARM
        VERIFY(strstr(logs[1],mode==VERSION ? "stage=unsupported-build" :
           mode>=UNKNOWN_IMAGE ? "stage=skipped" : "stage=unsupported-model"));
        if (mode>=UNKNOWN_IMAGE) VERIFY(strstr(logs[1],"workspace=non-native"));
#endif
        return error;
    }
    int keep_slide = (mode >= GAX && mode <= UNKNOWN_SLIDE) || mode == GAX_NO_PILL;
    int keep_home = (mode >= NO_PILL && mode <= BAD_SETTER) || mode == FOREIGN_FACTORY;
    unsigned plan = 31u - 4u * keep_slide - 16u * keep_home;
    int writes = 5 - keep_slide - keep_home;
    VERIFY(set_count == writes && ns_owned() == plan && enabled == plan);
    if (set_count != writes) return error;
    if (mode == LATE_SETTER) setMethod.function = 0;
    if (mode == SHADOW) alternate.function = methods[0].function;
    worker = mode == WORKER_CHILD;
    id result = request_child();
    worker = 0;
    VERIFY(result == (mode == OTHER_CHILD ? &other : mode == SELF_CHILD ? &target :
        mode == NIL_CHILD ? 0 : &ornament));
    VERIFY(made == (mode == REENTER ? 2u : 1u));
    VERIFY(hidden == (!keep_home && (mode < OTHER_CHILD || mode > LATE_SETTER)));
    VERIFY(calls[HOME] == (keep_home ? 0u : made) && calls[HOME_HIDDEN] == hidden);
    for (int i = 0; i < 1000; ++i) query();
    if (mode == QUEUE_FAIL) {
        VERIFY(!log_count && !audit.task && !wait_count); return error;
    }
    if (mode == LOG_BLOCKED) {
        VERIFY(warnings == 2 && !wait_count);
        run(audit); drain();
        VERIFY(warnings == 3 && log_count == 3); return error;
    }
    VERIFY(log_count == 2 && wait_count == 1 && slow.task);
    run(slow); slow.task = 0;
    query();
    if (mode == LOG_LOST) {
        VERIFY(!recording && wait_count == 1 && warnings == 1);
        return error;
    }
    VERIFY(wait_count == 2);
    run(slow);
    if (mode == OTHER_OWNER) methods[2].function = (IMP)prior;
    run(audit); drain();
    VERIFY(log_count == 5 && !warnings && set_count == writes);
    VERIFY(owned == (mode == OTHER_OWNER ? 27u : mode == SHADOW ? 30u : plan));
#ifndef NS_ARM
    VERIFY(strstr(logs[0], "stage=begin") && strstr(logs[1], plan == ALL ? "stage=active" : "stage=partial"));
    VERIFY(strstr(logs[2], "workspace_reads=1000 grid_checks=1000"));
    VERIFY(strstr(logs[2], keep_slide ? "slide_checks=0 unpin_checks=1000" :
                                     "slide_checks=1000 unpin_checks=1000"));
    if (keep_slide) {
        VERIFY(strstr(logs[1], "slide=non-native"));
        VERIFY(strstr(logs[1], mode == OTHER_SLIDE ? "slide_origin=other" :
             mode == UNKNOWN_SLIDE ? "slide_origin=unknown" : "slide_origin=guided-access"));
    }
    VERIFY(!strstr(logs[1], "/other/") && !strstr(logs[1], "/System/"));
    VERIFY(strstr(logs[2], hidden ? "home_hidden=1" : "home_hidden=0"));
    VERIFY(strstr(logs[3], "workspace_reads=1001"));
    VERIFY(strstr(logs[4], mode == OTHER_OWNER || mode == SHADOW ? "stage=superseded" : "stage=verify"));
    for (int i = 0; i < log_count; ++i) {
        VERIFY(!strstr(logs[i],"iPad13") && !strstr(logs[i],"19C56") && !strstr(logs[i],"Reynard"));
        if (!mode || mode == GAX) fputs(logs[i], stdout);
    }
#endif
    return error;
}
#ifndef NS_ARM
#include <stdlib.h>
int main(int argc, char **argv) {
    assert(argc==2);
    int n=atoi(argv[1]);
    assert(n>=0 && n<CASES);
    int e=simulate(n);
    if (e) fprintf(stderr,"simulation case %d failed at line %d\n",n,e);
    return e != 0;
}
#endif
