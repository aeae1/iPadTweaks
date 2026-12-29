// GNU libobjc fixtures for the production policy. Each case has a fresh process.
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

enum { GATES = 5, PILL = 4, ALL_GATES = 31, REQUIRED = 11, THREADS = 4, ROUNDS = 10000 };
enum Case {
    ALLOW, DENY, CONCURRENT, WRONG_PARENT, MISSING_CLASS, MISSING_METHOD,
    CASE_INHERITED, CASE_FOREIGN, BAD_RETURN, BAD_ARGUMENT,
    NO_PILL, NO_SETTER, BAD_SETTER, FOREIGN_SETTER, OVERRIDE_SETTER, BOTH_OPTIONAL,
    LATE_SETTER, LATE_CATEGORY, PRECHECK_RACE, SWAP_RACE, FINAL_RACE
};
static const char *const names[GATES] = {
    "isMedusaEnabled", "displayItemSupportsMedusa:",
    "_shouldBeginFloatingApplicationPresentGesture:",
    "_shouldSplitViewApplicationUnpinGesture:receiveTouch:", "_newPillView"
};
static const char *const types[GATES] = {
    "B16@0:8", "B24@0:8@16", "B24@0:8@16", "B32@0:8@16@24", "@16@0:8"
};
typedef _Bool (*Getter)(id, SEL);
typedef _Bool (*OneArg)(id, SEL, id);
typedef _Bool (*TwoArgs)(id, SEL, id, id);
typedef id (*Factory)(id, SEL);
static SEL selectors[GATES], hiddenSelector;
static id owners[GATES], item, gesture, touch, testPill, factoryResult;
static _Bool prior;
static atomic_uint calls[GATES], hits[GATES + 1], hiddenCalls;
static pthread_t mainThread;
static IMP native[GATES], foreign;
static Method before[GATES], shadowMethod;
static Class shadowClass;
static enum Case scenario;
static unsigned which, written;
static IMP displaced;
static _Bool interrupted, reenter;
static _Bool query(unsigned i, _Bool nilArgs);

int pthread_main_np(void) { return pthread_equal(mainThread, pthread_self()); }
// GNU libobjc's inline object_getClass reads the first word of an instance.
Class object_getClass(id obj) {
    Class cls = NULL;
    if (obj) memcpy(&cls, obj, sizeof cls);
    return cls;
}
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
static id makePill(id v, SEL s) {
    original(PILL, v, s);
    return factoryResult;
}
static void testHide(id v, SEL s, _Bool value) {
    assert(pthread_main_np() && v == testPill && s == hiddenSelector && value);
    atomic_fetch_add_explicit(&hiddenCalls, 1, memory_order_relaxed);
    if (reenter) {
        reenter = 0;
        assert(query(PILL, 0));
    }
}
static void otherHide(id v, SEL s, _Bool value) {
    (void)v; (void)s; (void)value;
    _exit(101);
}
static _Bool unrelated(id v, SEL s, id x) {
    assert(v && s && x == gesture);
    return 1;
}
static const char *ns_origin(IMP p) {
    if (!p || p == foreign) return "other";
    if (p == (IMP)testHide) return "uikit";
    for (unsigned i = 0; i < GATES; i++)
        if (p == native[i]) return "springboard";
    return "other";
}
static void ns_hit(unsigned i) {
    assert(i <= GATES);
    atomic_fetch_add_explicit(&hits[i], 1, memory_order_relaxed);
}

// A real competing wrapper can keep invoking the replacement it displaced.
static _Bool wrapRead(id v, SEL s) { return ((Getter)displaced)(v, s); }
static _Bool wrapOne(id v, SEL s, id x) { return ((OneArg)displaced)(v, s, x); }
static _Bool wrapTwo(id v, SEL s, id x, id y) { return ((TwoArgs)displaced)(v, s, x, y); }
static id wrapFactory(id v, SEL s) { return ((Factory)displaced)(v, s); }
static IMP competitor(unsigned i) {
    return i == 0 ? (IMP)wrapRead : i == 3 ? (IMP)wrapTwo :
           i == PILL ? (IMP)wrapFactory : (IMP)wrapOne;
}
static _Bool query(unsigned i, _Bool nilArgs) {
    id v = owners[i];
    SEL s = selectors[i];
    IMP f = objc_msg_lookup(v, s);
    if (!i) return ((Getter)f)(v, s);
    if (i == PILL) return ((Factory)f)(v, s) == factoryResult;
    if (i == 3) return ((TwoArgs)f)(v, s, nilArgs ? NULL : gesture, nilArgs ? NULL : touch);
    return ((OneArg)f)(v, s, nilArgs ? NULL : i == 1 ? item : gesture);
}
static void assertPassthrough(unsigned i) {
    unsigned count = calls[i], h = hiddenCalls;
    assert(query(i, 0) == (i == PILL || prior));
    assert(calls[i] == count + 1 && hiddenCalls == h);
}
static void compete(void) {
    assert(!interrupted);
    interrupted = 1;
    displaced = method_setImplementation(before[which], competitor(which));
    assert(displaced);
}
static IMP observedChange(Method method, IMP value) {
    unsigned i = 0;
    while (i < GATES && before[i] != method) ++i;
    assert(i < GATES && !(written & (1u << i))); // No rollback writes.
    assert(!(written & ((1u << i) - 1))); // Broadest decision last.
    written |= 1u << i;
    if (scenario == SWAP_RACE && i == which) compete();
    IMP old = method_setImplementation(method, value);
    // A query between writes must still reach the validated original.
    assertPassthrough(i);
    if ((scenario == PRECHECK_RACE && i == which + 1) ||
        (scenario == FINAL_RACE && i == which)) compete();
    return old;
}
// Simulate a category taking precedence, leaving the old Method untouched.
static Method currentMethod(Class cls, SEL sel) {
    if (shadowMethod && cls == shadowClass && sel == selectors[0]) return shadowMethod;
    return class_getInstanceMethod(cls, sel);
}
#define class_getInstanceMethod currentMethod
#define method_setImplementation observedChange
#include "Policy.h"
#undef method_setImplementation
#undef class_getInstanceMethod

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
            assert(query(i, n & 1) == (i == PILL));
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
static unsigned expectedMask(void) {
    if (scenario == WRONG_PARENT || scenario >= PRECHECK_RACE) return 0;
    if (scenario == BOTH_OPTIONAL) return REQUIRED;
    if (scenario >= NO_PILL && scenario <= OVERRIDE_SETTER) return ALL_GATES & ~(1u << PILL);
    if (scenario >= MISSING_CLASS && scenario <= BAD_ARGUMENT) {
        // The two gesture selectors share one class, including the required unpin gate.
        if (scenario == MISSING_CLASS && which == 2) return 0;
        return REQUIRED & (1u << which) ? 0 : ALL_GATES & ~(1u << which);
    }
    return ALL_GATES;
}
static void checkPreflight(unsigned expected) {
    for (unsigned i = 0; i < GATES; i++) {
        enum Result result = checks[i].result;
        if (expected & (1u << i)) assert(result == ACTIVE);
        else if (scenario == WRONG_PARENT && !i) assert(result == BAD_PARENT);
        else if (scenario == MISSING_CLASS && !owners[i]) assert(result == NO_CLASS);
        else if (scenario == MISSING_METHOD && i == which) assert(result == MISSING);
        else if (scenario == CASE_INHERITED && i == which) assert(result == INHERITED);
        else if (scenario == CASE_FOREIGN && i == which) assert(result == FOREIGN);
        else if ((scenario == BAD_RETURN || scenario == BAD_ARGUMENT) && i == which)
            assert(result == BAD_ABI);
        else if (scenario == BOTH_OPTIONAL && i == 2) assert(result == MISSING);
        else if (i == PILL && scenario >= NO_PILL && scenario <= BOTH_OPTIONAL) {
            assert(result == (scenario == NO_PILL ? NO_CLASS : scenario == NO_SETTER ? MISSING :
                              scenario == BAD_SETTER ? BAD_ABI : FOREIGN));
        } else assert(result == READY);
    }
}
static void checkHome(Class view, Class pillClass) {
    unsigned n = calls[PILL], h = hiddenCalls;
    id wrong = instance(view), subclass = instance(makeClass(pillClass, "DifferentPill"));
    id results[] = {NULL, owners[PILL], wrong, subclass, testPill};
    for (unsigned j = 0; j < sizeof results / sizeof results[0]; ++j) {
        factoryResult = results[j];
        ++n;
        assert(query(PILL, 0) && calls[PILL] == n);
        if (factoryResult == testPill) ++h;
        assert(hiddenCalls == h && hits[GATES] == h);
    }
    assert(hits[PILL] == 5);
    if (scenario == ALLOW) {
        // Nested factory calls still return the original object, without a second hide.
        reenter = 1;
        assert(query(PILL, 0) && !reenter && calls[PILL] == n + 2);
        assert(hits[PILL] == 7 && hiddenCalls == h + 1 && hits[GATES] == h + 1);
        assert(query(PILL, 0) && hiddenCalls == h + 2); // Guard cleared.
    }
    object_dispose(wrong);
    object_dispose(subclass);
}
static void run(void) {
    mainThread = pthread_self();
    prior = scenario != DENY;
    native[0] = (IMP)workspace;
    native[1] = (IMP)supports;
    native[2] = (IMP)present;
    native[3] = (IMP)unpin;
    native[PILL] = (IMP)makePill;
    if (scenario == CASE_FOREIGN) foreign = native[which];
    if (scenario == FOREIGN_SETTER || scenario == BOTH_OPTIONAL) foreign = (IMP)testHide;

    Class root = makeClass(NULL, "TestRoot");
    Class base = makeClass(root, "SBWorkspace");
    Class vc = makeClass(root, "UIViewController");
    Class view = makeClass(root, "UIView");
    Class pillClass = makeClass(view, scenario == NO_PILL ? "OtherPill" : "MTLumaDodgePillView");
    hiddenSelector = sel_registerName("setHidden:");
    if (scenario != NO_SETTER)
        assert(class_addMethod(view, hiddenSelector, (IMP)testHide,
                               scenario == BAD_SETTER ? "v20@0:8i16" : "v20@0:8B16"));
    if (scenario == OVERRIDE_SETTER)
        assert(class_addMethod(pillClass, hiddenSelector, (IMP)otherHide, "v20@0:8B16"));
    factoryResult = testPill = instance(pillClass);
    Class parent[] = {scenario == WRONG_PARENT ? root : base, vc, root, root, view};
    Class cls[GATES];
    cls[0] = scenario == MISSING_CLASS && which == 0 ? NULL :
        makeClass(parent[0], "SBMainWorkspace");
    cls[1] = scenario == MISSING_CLASS && which == 1 ? NULL :
        makeClass(parent[1], "SBFluidSwitcherViewController");
    cls[2] = cls[3] = scenario == MISSING_CLASS && which == 2 ? NULL :
        makeClass(parent[2], "SBFluidSwitcherGestureManager");
    cls[PILL] = scenario == MISSING_CLASS && which == PILL ? NULL :
        makeClass(view, "SBHomeGrabberView");
    if (cls[PILL]) assert(class_addMethod(cls[PILL], hiddenSelector, (IMP)otherHide, "v20@0:8B16"));
    item = instance(makeClass(root, "SBDisplayItem"));
    gesture = instance(makeClass(root, "UIPanGestureRecognizer"));
    touch = instance(makeClass(root, "UITouch"));

    SEL other = sel_registerName("_shouldBeginSplitViewApplicationUnpinGesture:");
    if (cls[2]) assert(class_addMethod(cls[2], other, (IMP)unrelated, types[2]));
    Class sibling = makeClass(root, "AnotherManager");
    SEL shared = sel_registerName(names[2]);
    assert(class_addMethod(sibling, shared, (IMP)unrelated, types[2]));
    id peer = instance(sibling);

    unsigned callable = 0;
    for (unsigned i = 0; i < GATES; i++) {
        SEL s = selectors[i] = sel_registerName(names[i]);
        if (!cls[i]) continue;
        owners[i] = i == 3 ? owners[2] : instance(cls[i]);
        if ((i == which && scenario == MISSING_METHOD) || (i == 2 && scenario == BOTH_OPTIONAL)) continue;
        const char *type = types[i];
        if (i == which && scenario == BAD_RETURN) type = (const char *[]){
            "v16@0:8", "@24@0:8@16", "q24@0:8@16", "i32@0:8@16@24", "B16@0:8"
        }[i];
        if (i == which && scenario == BAD_ARGUMENT) type = (const char *[]){
            "B24@0:8@16", "B24@0:8q16", "B24@0:8:16", "B32@0:8@16d24", "@24@0:8@16"
        }[i];
        Class owner = i == which && scenario == CASE_INHERITED ? parent[i] : cls[i];
        assert(class_addMethod(owner, s, native[i], type));
        before[i] = class_getInstanceMethod(cls[i], s);
        assert(before[i] && method_getImplementation(before[i]) == native[i]);
        if (!strcmp(type, types[i])) {
            callable |= 1u << i;
            assertPassthrough(i); // Warm the dispatch cache.
        }
    }
    unsigned expected = expectedMask();
    assert(ns_install() == expected);
    if (scenario >= PRECHECK_RACE) {
        assert(interrupted && !expected);
        assert(checks[which].result == CHANGED);
        for (unsigned i = 0; i < GATES; ++i) assert(!ns_on(i));
        if (scenario != SWAP_RACE)
            assert(method_getImplementation(before[which]) == competitor(which));
        if (scenario == PRECHECK_RACE) assert(written == (ALL_GATES & ~((2u << which) - 1)));
        if (scenario == SWAP_RACE) assert(written == (ALL_GATES & ~((1u << which) - 1)));
    } else {
        assert(written == expected && ns_owned() == expected);
        checkPreflight(expected);
    }
    assert(!hiddenCalls);
    for (unsigned i = 0; i <= GATES; ++i) assert(!hits[i]);
    assert(((OneArg)objc_msg_lookup(peer, shared))(peer, shared, gesture));
    if (owners[2]) assert(((OneArg)objc_msg_lookup(owners[2], other))(owners[2], other, gesture));
    for (unsigned i = 0; i < GATES; i++) {
        unsigned bit = 1u << i;
        if (cls[i]) assert(class_getInstanceMethod(cls[i], selectors[i]) == before[i]);
        if (!(expected & bit)) {
            if (scenario < PRECHECK_RACE && before[i])
                assert(method_getImplementation(before[i]) == native[i]);
            if (callable & bit) assertPassthrough(i);
            assert(!hits[i]);
        } else if (i == PILL) {
            checkHome(view, pillClass);
        } else {
            unsigned count = calls[i];
            assert(!query(i, 0) && !query(i, 1));
            assert(calls[i] == count && hits[i] == 2);
        }
    }
    if (scenario == CONCURRENT) {
        unsigned h = hiddenCalls, count = calls[PILL];
        stress();
        assert(calls[PILL] == count + THREADS * ROUNDS && hiddenCalls == h && hits[GATES] == h);
        assert(hits[PILL] == 5 + THREADS * ROUNDS);
        for (unsigned i = 0; i < PILL; ++i) assert(hits[i] == 2 + THREADS * ROUNDS);
    }
    if (scenario == LATE_SETTER) {
        Method setter = class_getInstanceMethod(view, hiddenSelector);
        assert(method_setImplementation(setter, (IMP)otherHide) == (IMP)testHide);
        assertPassthrough(PILL);
        assert(method_getImplementation(setter) == (IMP)otherHide);
    }
    if (scenario == LATE_CATEGORY) {
        Class alternate = makeClass(cls[0], "CategoryFixture");
        assert(class_addMethod(alternate, selectors[0], (IMP)workspace, types[0]));
        shadowClass = cls[0];
        shadowMethod = class_getInstanceMethod(alternate, selectors[0]);
        assert(shadowMethod && shadowMethod != before[0]);
        assert(ns_owned() == (expected & ~1u));
        assert(method_getImplementation(before[0]) != native[0]);
    }
    if (scenario == ALLOW) {
        unsigned owned = expected;
        for (unsigned i = 0; i < GATES; i++) {
            method_setImplementation(before[i], competitor(i));
            owned &= ~(1u << i);
            assert(ns_owned() == owned);
            assert(method_getImplementation(before[i]) == competitor(i));
        }
    }
    for (unsigned i = 0; i < GATES; ++i) if (i != 3 && owners[i]) object_dispose(owners[i]);
    object_dispose(item);
    object_dispose(gesture);
    object_dispose(touch);
    object_dispose(peer);
    object_dispose(testPill);
}

int main(void) {
    static const char *const labels[] = {
        "native true", "native false", "concurrent", "wrong superclass",
        "missing class", "missing method", "inherited", "foreign implementation",
        "wrong return type", "wrong arguments", "missing pill", "missing setter",
        "wrong setter type", "foreign setter", "setter override", "both optional skipped",
        "later setter replacement", "later category", "writer before next check",
        "writer during swap", "forwarding wrapper after swap"
    };
    unsigned passed = 0;
    for (scenario = ALLOW; scenario <= FINAL_RACE; scenario++) {
        unsigned count = (scenario >= MISSING_CLASS && scenario <= BAD_ARGUMENT) ||
                         scenario >= PRECHECK_RACE ? GATES : 1;
        for (which = 0; which < count; ++which) {
            if (scenario == MISSING_CLASS && which == 3) continue;
            if (scenario == PRECHECK_RACE && which == GATES - 1) continue;
            pid_t pid = fork();
            assert(pid >= 0);
            if (!pid) {
                alarm(15);
                run();
                _exit(0);
            }
            int status;
            assert(waitpid(pid, &status, 0) == pid);
            if (!WIFEXITED(status) || WEXITSTATUS(status)) {
                fprintf(stderr, "FAIL %s, target %s (status %d)\n", labels[scenario], names[which], status);
                return 1;
            }
            passed++;
        }
    }
    printf("PASS %u policy scenarios, %d concurrent decisions\n", passed, THREADS * ROUNDS * GATES);
    return 0;
}
