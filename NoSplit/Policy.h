#ifndef NS_POLICY_H
#define NS_POLICY_H
#include "runtime.h"

// The caller provides ns_native(IMP) and ns_hit(index). Preflight every
// entry before changing any. No Objective-C messages, direct I/O or original
// method calls in a replacement. Skip inherited and non-native methods.
enum { WORKSPACE, PAIRING, PRESENT, UNPIN, CHECKS };
enum Result {
    UNCHECKED, NO_CLASS, BAD_PARENT, MISSING, INHERITED, BAD_ABI,
    FOREIGN, READY, CHANGED, ACTIVE, RESTORED
};
struct Check {
    Method method;
    IMP original;
    IMP replacement;
    enum Result result;
};
static struct Check checks[CHECKS];

static _Bool ns_workspace(id self, SEL cmd) {
    (void)self; (void)cmd;
    ns_hit(WORKSPACE);
    return 0;
}
static _Bool ns_pairing(id self, SEL cmd, id item) {
    (void)self; (void)cmd; (void)item;
    ns_hit(PAIRING);
    return 0;
}
static _Bool ns_present(id self, SEL cmd, id gesture) {
    (void)self; (void)cmd; (void)gesture;
    ns_hit(PRESENT);
    return 0;
}
static _Bool ns_unpin(id self, SEL cmd, id gesture, id touch) {
    (void)self; (void)cmd; (void)gesture; (void)touch;
    ns_hit(UNPIN);
    return 0;
}

static int ns_equal(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static enum Result ns_prepare(unsigned i, Class cls, const char *name,
                              const char *type, IMP replacement) {
    if (!cls) return NO_CLASS;
    Class parent = class_getSuperclass(cls);
    if (!parent || (i == WORKSPACE && parent != objc_lookUpClass("SBWorkspace")))
        return BAD_PARENT;
    SEL sel = sel_registerName(name);
    Method method = sel ? class_getInstanceMethod(cls, sel) : 0;
    if (!method) return MISSING;
    if (method == class_getInstanceMethod(parent, sel)) return INHERITED;
    if (!ns_equal(method_getTypeEncoding(method), type)) return BAD_ABI;
    IMP orig = method_getImplementation(method);
    if (!orig || !ns_native(orig)) return FOREIGN;
    checks[i].method = method;
    checks[i].original = orig;
    checks[i].replacement = replacement;
    return READY;
}

// Status bitmask only. A later load can supersede a method. Don't fight it.
static unsigned ns_owned(void) {
    unsigned mask = 0;
    for (unsigned i = 0; i < CHECKS; ++i) {
        struct Check *p = checks + i;
        if (p->method && method_getImplementation(p->method) == p->replacement)
            mask |= 1u << i;
    }
    return mask;
}

static int ns_install(void) {
    Class workspace = objc_lookUpClass("SBMainWorkspace");
    Class switcher = objc_lookUpClass("SBFluidSwitcherViewController");
    Class gestures = objc_lookUpClass("SBFluidSwitcherGestureManager");
    checks[WORKSPACE].result = ns_prepare(WORKSPACE, workspace,
        "isMedusaEnabled", "B16@0:8", (IMP)ns_workspace);
    checks[PAIRING].result = ns_prepare(PAIRING, switcher,
        "displayItemSupportsMedusa:", "B24@0:8@16", (IMP)ns_pairing);
    checks[PRESENT].result = ns_prepare(PRESENT, gestures,
        "_shouldBeginFloatingApplicationPresentGesture:", "B24@0:8@16", (IMP)ns_present);
    checks[UNPIN].result = ns_prepare(UNPIN, gestures,
        "_shouldSplitViewApplicationUnpinGesture:receiveTouch:", "B32@0:8@16@24",
        (IMP)ns_unpin);
    for (unsigned i = 0; i < CHECKS; ++i)
        if (checks[i].result != READY) return 0;

    // Main queue, broadest decision last. Method replacement has no atomic
    // compare-and-swap. If another writer is observed, restore only entries
    // still owned by us and never try again in this process.
    for (unsigned j = CHECKS; j > 0; --j) {
        struct Check *p = checks + (j - 1);
        if (method_getImplementation(p->method) != p->original) {
            p->result = CHANGED;
            break;
        }
        IMP old = method_setImplementation(p->method, p->replacement);
        if (old != p->original) {
            if (old && method_getImplementation(p->method) == p->replacement)
                method_setImplementation(p->method, old);
            p->result = CHANGED;
            break;
        }
        p->result = ACTIVE;
    }
    if (checks[WORKSPACE].result == ACTIVE && ns_owned() == (1u << CHECKS) - 1)
        return 1;
    for (unsigned i = 0; i < CHECKS; ++i) {
        struct Check *p = checks + i;
        if (p->result != ACTIVE) continue;
        if (method_getImplementation(p->method) == p->replacement) {
            method_setImplementation(p->method, p->original);
            p->result = RESTORED;
        } else p->result = CHANGED;
    }
    return 0;
}
#endif
