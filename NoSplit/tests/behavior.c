// Exercise the production policy against synthetic classes on GNU libobjc.
// A fresh child per case prevents a previous installation masking a failure.
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "runtime.h"

#ifdef NDEBUG
#error "These tests require assertions"
#endif

extern Class objc_allocateClassPair(Class, const char *, size_t);
extern void objc_registerClassPair(Class);
extern _Bool class_addMethod(Class, SEL, IMP, const char *);
extern id class_createInstance(Class, size_t);
extern id object_dispose(id);
extern IMP objc_msg_lookup(id, SEL);

enum { GATES = 4, THREADS = 4, ROUNDS = 10000 };
static IMP native[GATES], foreign;
static atomic_uint hits[GATES];
static unsigned changes;
static Method trigger, interrupted;
static IMP rival;
static int beforeSwap;

// Simulate an image boundary and count every write, even a later rollback.
static int ns_native(IMP p) {
    for (unsigned i = 0; i < GATES; i++)
        if (p == native[i]) return p && p != foreign;
    return 0;
}
static void ns_hit(unsigned i) {
    assert(i < GATES);
    atomic_fetch_add_explicit(&hits[i], 1, memory_order_relaxed);
}
static IMP observedChange(Method method, IMP value) {
    changes++;
    if (method != trigger) return method_setImplementation(method, value);
    // Model one other writer, with deterministic ordering around the real swap.
    trigger = NULL;
    if (beforeSwap) method_setImplementation(interrupted, rival);
    IMP old = method_setImplementation(method, value);
    if (!beforeSwap) method_setImplementation(interrupted, rival);
    return old;
}
#define method_setImplementation observedChange
#include "Policy.h"
#undef method_setImplementation

typedef _Bool (*Getter)(id, SEL);
typedef _Bool (*OneArg)(id, SEL, id);
typedef _Bool (*TwoArgs)(id, SEL, id, id);
static const char *const names[] = {
    "isMedusaEnabled", "displayItemSupportsMedusa:",
    "_shouldBeginFloatingApplicationPresentGesture:",
    "_shouldSplitViewApplicationUnpinGesture:receiveTouch:"
};
static const char *const types[] = {
    "B16@0:8", "B24@0:8@16", "B24@0:8@16", "B32@0:8@16@24"
};
static SEL selectors[GATES];
static id owners[GATES], item, gesture, touch;
static _Bool prior;
static atomic_uint calls[GATES];

static _Bool original(unsigned i, id self, SEL sel) {
    assert(self == owners[i] && sel == selectors[i]);
    atomic_fetch_add_explicit(&calls[i], 1, memory_order_relaxed);
    return prior;
}
static _Bool workspace(id v, SEL s) { return original(0, v, s); }
static _Bool supports(id v, SEL s, id x) {
    assert(x == item);
    return original(1, v, s);
}
static _Bool present(id v, SEL s, id x) {
    assert(x == gesture);
    return original(2, v, s);
}
static _Bool unpin(id v, SEL s, id x, id y) {
    assert(x == gesture && y == touch);
    return original(3, v, s);
}
static _Bool unrelated(id v, SEL s, id x) {
    assert(v && s && x == gesture);
    return 1;
}
// Distinct, type-correct IMPs. The policy must never call the other writer.
static _Bool rivalRead(id v, SEL s) { (void)v; (void)s; _exit(101); }
static _Bool rivalOne(id v, SEL s, id x) { (void)x; return rivalRead(v, s); }
static _Bool rivalTwo(id v, SEL s, id x, id y) { (void)y; return rivalOne(v, s, x); }
static IMP competitor(unsigned i) {
    return i == 0 ? (IMP)rivalRead : i == 3 ? (IMP)rivalTwo : (IMP)rivalOne;
}
static _Bool query(unsigned i, _Bool nilArgs) {
    id v = owners[i];
    SEL s = selectors[i];
    IMP f = objc_msg_lookup(v, s);
    if (!i) return ((Getter)f)(v, s);
    if (i == 3) return ((TwoArgs)f)(v, s, nilArgs ? NULL : gesture, nilArgs ? NULL : touch);
    return ((OneArg)f)(v, s, nilArgs ? NULL : i == 1 ? item : gesture);
}
static Class makeClass(Class parent, const char *name) {
    Class c = objc_allocateClassPair(parent, name, 0);
    assert(c);
    objc_registerClassPair(c);
    return c;
}
static id instance(Class c) {
    id v = class_createInstance(c, 0);
    assert(v);
    return v;
}

static pthread_barrier_t start;
static void *worker(void *unused) {
    (void)unused;
    int r = pthread_barrier_wait(&start);
    assert(!r || r == PTHREAD_BARRIER_SERIAL_THREAD);
    for (unsigned n = 0; n < ROUNDS; n++)
        for (unsigned i = 0; i < GATES; i++)
            assert(!query(i, n & 1));
    return NULL;
}
static void stress(void) {
    pthread_t workers[THREADS];
    assert(!pthread_barrier_init(&start, NULL, THREADS));
    for (unsigned i = 0; i < THREADS; i++)
        assert(!pthread_create(&workers[i], NULL, worker, NULL));
    for (unsigned i = 0; i < THREADS; i++) assert(!pthread_join(workers[i], NULL));
    assert(!pthread_barrier_destroy(&start));
}

enum Case { ALLOW, DENY, CONCURRENT, WRONG_PARENT, MISSING_CLASS,
            MISSING_METHOD, CASE_INHERITED, CASE_FOREIGN, BAD_RETURN, BAD_ARGUMENT,
            PRECHECK_RACE, SWAP_RACE, FINAL_RACE };

static enum Result expectedStatus(enum Case c, unsigned which, unsigned i) {
    if (c <= CONCURRENT) return ACTIVE;
    if (c >= PRECHECK_RACE) {
        if (i == which) return CHANGED;
        return i > which || c == FINAL_RACE ? RESTORED : READY;
    }
    if (c == MISSING_CLASS && which == 2 && i == 3) return NO_CLASS;
    if (i != which) return READY;
    switch (c) {
        case WRONG_PARENT: return BAD_PARENT;
        case MISSING_CLASS: return NO_CLASS;
        case MISSING_METHOD: return MISSING;
        case CASE_INHERITED: return INHERITED;
        case CASE_FOREIGN: return FOREIGN;
        default: return BAD_ABI;
    }
}

static void run(enum Case scenario, unsigned which) {
    const _Bool active = scenario <= CONCURRENT;
    prior = scenario != DENY;
    native[0] = (IMP)workspace;
    native[1] = (IMP)supports;
    native[2] = (IMP)present;
    native[3] = (IMP)unpin;
    if (scenario == CASE_FOREIGN) foreign = native[which];

    Class root = makeClass(NULL, "TestRoot");
    Class base = makeClass(root, "SBWorkspace");
    Class vc = makeClass(root, "UIViewController");
    Class parent[] = {scenario == WRONG_PARENT ? root : base, vc, root, root};
    Class cls[GATES];
    cls[0] = scenario == MISSING_CLASS && which == 0 ? NULL :
        makeClass(parent[0], "SBMainWorkspace");
    cls[1] = scenario == MISSING_CLASS && which == 1 ? NULL :
        makeClass(parent[1], "SBFluidSwitcherViewController");
    cls[2] = cls[3] = scenario == MISSING_CLASS && which == 2 ? NULL :
        makeClass(parent[2], "SBFluidSwitcherGestureManager");
    item = instance(makeClass(root, "SBDisplayItem"));
    gesture = instance(makeClass(root, "UIPanGestureRecognizer"));
    touch = instance(makeClass(root, "UITouch"));

    // An unrelated method on the manager and the same selector on a sibling
    // must survive, including when the fourth preflight check fails.
    SEL other = sel_registerName("_shouldBeginSplitViewApplicationUnpinGesture:");
    if (cls[2]) assert(class_addMethod(cls[2], other, (IMP)unrelated, types[2]));
    Class sibling = makeClass(root, "AnotherManager");
    SEL shared = sel_registerName(names[2]);
    assert(class_addMethod(sibling, shared, (IMP)unrelated, types[2]));
    id peer = instance(sibling);

    Method before[GATES] = {0};
    for (unsigned i = 0; i < GATES; i++) {
        SEL s = selectors[i] = sel_registerName(names[i]);
        if (!cls[i]) continue;
        owners[i] = i == 3 ? owners[2] : instance(cls[i]);
        if (i == which && scenario == MISSING_METHOD) continue;
        const char *type = types[i];
        if (i == which && scenario == BAD_RETURN) type = (const char *[]){
            "v16@0:8", "@24@0:8@16", "q24@0:8@16", "i32@0:8@16@24"
        }[i];
        if (i == which && scenario == BAD_ARGUMENT) type = (const char *[]){
            "B24@0:8@16", "B24@0:8q16", "B24@0:8:16", "B32@0:8@16d24"
        }[i];
        Class owner = i == which && scenario == CASE_INHERITED ? parent[i] : cls[i];
        assert(class_addMethod(owner, s, native[i], type));
        before[i] = class_getInstanceMethod(cls[i], s);
        assert(before[i] && method_getImplementation(before[i]) == native[i]);
        // Populate the dispatch cache before installing the policy.
        if (!strcmp(type, types[i])) assert(query(i, 0) == prior);
    }
    unsigned initial[GATES];
    for (unsigned i = 0; i < GATES; i++) initial[i] = calls[i];
    unsigned writes = active ? GATES : 0;
    if (scenario >= PRECHECK_RACE) {
        // Installation visits the slots in reverse. PRECHECK changes a future
        // slot, SWAP changes the current slot, FINAL supersedes a new hook.
        rival = competitor(which);
        interrupted = before[which];
        trigger = before[which + (scenario == PRECHECK_RACE)];
        beforeSwap = scenario == SWAP_RACE;
        if (scenario == PRECHECK_RACE) writes = 2 * (GATES - which - 1);
        else if (scenario == SWAP_RACE) writes = 2 * (GATES - which);
        else writes = 2 * GATES - 1;
    }
    assert(ns_install() == active);
    assert(!trigger && changes == writes);
    const unsigned all = (1u << GATES) - 1;
    assert(ns_owned() == (active ? all : 0));
    for (unsigned i = 0; i < GATES; i++) {
        assert(checks[i].result == expectedStatus(scenario, which, i));
        if (cls[i]) assert(class_getInstanceMethod(cls[i], selectors[i]) == before[i]);
        if (before[i]) {
            IMP current = method_getImplementation(before[i]);
            if (active) assert(current != native[i]);
            else assert(current == (before[i] == interrupted ? rival : native[i]));
        }
        assert(!hits[i] && calls[i] == initial[i]);
    }
    assert(((OneArg)objc_msg_lookup(peer, shared))(peer, shared, gesture));
    if (owners[2]) assert(((OneArg)objc_msg_lookup(owners[2], other))(owners[2], other, gesture));
    if (active) {
        for (unsigned i = 0; i < GATES; i++) {
            assert(!query(i, 0) && !query(i, 1));
            for (unsigned j = 0; j < GATES; j++) assert(hits[j] == (j <= i ? 2u : 0u));
        }
        if (scenario == CONCURRENT) stress();
    }
    unsigned expected = !active ? 0 : scenario == CONCURRENT ? 2 + THREADS * ROUNDS : 2;
    for (unsigned i = 0; i < GATES; i++)
        assert(hits[i] == expected && calls[i] == initial[i]);
    if (active) {
        // Read status after late replacements. Observing a conflict must not
        // reinstall a hook, replace the competitor, or update hit counters.
        unsigned owned = all;
        for (unsigned i = 0; i < GATES; i++) {
            method_setImplementation(before[i], competitor(i));
            owned &= ~(1u << i);
            assert(ns_owned() == owned);
            assert(method_getImplementation(before[i]) == competitor(i));
            assert(hits[i] == expected && changes == writes);
        }
    }
    for (unsigned i = 0; i < 3; i++) if (owners[i]) object_dispose(owners[i]);
    object_dispose(item);
    object_dispose(gesture);
    object_dispose(touch);
    object_dispose(peer);
}

int main(void) {
    static const char *const labels[] = {
        "native true", "native false", "concurrent", "wrong superclass",
        "missing class", "missing method", "inherited", "foreign implementation",
        "wrong return type", "wrong arguments", "writer before next check",
        "writer during swap", "writer after swap"
    };
    unsigned passed = 0;
    for (enum Case c = ALLOW; c <= FINAL_RACE; c++) {
        unsigned count = c < MISSING_CLASS ? 1 : (c == MISSING_CLASS || c == PRECHECK_RACE) ? 3 : GATES;
        for (unsigned i = 0; i < count; i++) {
            pid_t pid = fork();
            assert(pid >= 0);
            if (!pid) {
                alarm(15);
                run(c, i);
                _exit(0);
            }
            int status;
            assert(waitpid(pid, &status, 0) == pid);
            if (!WIFEXITED(status) || WEXITSTATUS(status)) {
                fprintf(stderr, "FAIL %s, target %s (status %d)\n", labels[c], names[i], status);
                return 1;
            }
            passed++;
        }
    }
    printf("PASS %u policy scenarios, %d concurrent decisions\n", passed, THREADS * ROUNDS * GATES);
    return 0;
}
