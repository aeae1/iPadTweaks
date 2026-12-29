#ifndef NS_POLICY_H
#define NS_POLICY_H
#include "runtime.h"

// The caller provides ns_origin(IMP) and ns_hit(index). Check each class,
// selector, local implementation, signature and image before any writes.
enum { WORKSPACE, PAIRING, PRESENT, UNPIN, HOME, CHECKS, HOME_HIDDEN = CHECKS };
enum { ALL = (1u << CHECKS) - 1, CORE = (1u<<WORKSPACE) | (1u<<PAIRING) | (1u<<UNPIN) };
enum Result {
    UNCHECKED, NO_CLASS, BAD_PARENT, MISSING, INHERITED, BAD_ABI,
    FOREIGN, READY, CHANGED, ACTIVE, INERT
};
struct Check {
    Class cls;
    SEL sel;
    Method method;
    IMP original;
    IMP replacement;
    enum Result result;
};
static struct Check checks[CHECKS];
static const char *slide_origin;
static unsigned enabled;
static Class pill;
static SEL hide;
static Method setter;
static IMP set_hidden;

static int ns_equal(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

// Until the one commit at the end, even a callback captured by a competing
// wrapper forwards unchanged to the preflighted system implementation.
static int ns_on(unsigned i) {
    return (__atomic_load_n(&enabled, __ATOMIC_ACQUIRE) & (1u << i)) != 0;
}
static _Bool ns_workspace(id self, SEL cmd) {
    if (!ns_on(WORKSPACE))
        return ((_Bool (*)(id, SEL))checks[WORKSPACE].original)(self, cmd);
    ns_hit(WORKSPACE);
    return 0;
}
static _Bool ns_pairing(id self, SEL cmd, id item) {
    if (!ns_on(PAIRING))
        return ((_Bool (*)(id, SEL, id))checks[PAIRING].original)(self, cmd, item);
    ns_hit(PAIRING);
    return 0;
}
static _Bool ns_present(id self, SEL cmd, id gesture) {
    if (!ns_on(PRESENT))
        return ((_Bool (*)(id, SEL, id))checks[PRESENT].original)(self, cmd, gesture);
    ns_hit(PRESENT);
    return 0;
}
static _Bool ns_unpin(id self, SEL cmd, id gesture, id touch) {
    if (!ns_on(UNPIN))
        return ((_Bool (*)(id, SEL, id, id))checks[UNPIN].original)(self, cmd, gesture, touch);
    ns_hit(UNPIN);
    return 0;
}

// _newPillView returns a retained decoration. Preserve its identity and
// ownership. Never send setHidden: to SBHomeGrabberView itself, which rejects
// it. Do not touch its separate pointer view or gesture recognizers.
static id ns_new_pill(id self, SEL cmd) {
    static int hiding; // Accessed only from the main thread.
    int active = ns_on(HOME);
    id child = ((id (*)(id, SEL))checks[HOME].original)(self, cmd);
    if (active) {
        ns_hit(HOME);
        if (child && child != self && pthread_main_np() && !hiding &&
            object_getClass(child) == pill &&
            class_getInstanceMethod(pill, hide) == setter &&
            method_getImplementation(setter) == set_hidden) {
            hiding = 1;
            ((void (*)(id, SEL, _Bool))set_hidden)(child, hide, 1);
            hiding = 0;
            ns_hit(HOME_HIDDEN);
        }
    }
    return child;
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
    const char *image = orig ? ns_origin(orig) : "unknown";
    if (i == PRESENT) slide_origin = ns_equal(image, "uikit") ? "other" : image;
    if (!orig || !ns_equal(image, "springboard")) return FOREIGN;
    checks[i].cls = cls;
    checks[i].sel = sel;
    checks[i].method = method;
    checks[i].original = orig;
    checks[i].replacement = replacement;
    return READY;
}

static enum Result ns_prepare_home(void) {
    Class view = objc_lookUpClass("UIView");
    pill = objc_lookUpClass("MTLumaDodgePillView");
    if (!view || !pill || pill == view) return NO_CLASS;
    hide = sel_registerName("setHidden:");
    setter = hide ? class_getInstanceMethod(view, hide) : 0;
    if (!setter) return MISSING;
    if (class_getInstanceMethod(pill, hide) != setter) return FOREIGN;
    if (!ns_equal(method_getTypeEncoding(setter), "v20@0:8B16")) return BAD_ABI;
    set_hidden = method_getImplementation(setter);
    if (!set_hidden || !ns_equal(ns_origin(set_hidden), "uikit")) return FOREIGN;
    return ns_prepare(HOME, objc_lookUpClass("SBHomeGrabberView"),
                      "_newPillView", "@16@0:8", (IMP)ns_new_pill);
}

// A late category can hide a method while leaving its old IMP unchanged.
static int ns_matches(const struct Check *p, IMP expected) {
    return p->method && class_getInstanceMethod(p->cls, p->sel) == p->method &&
           method_getImplementation(p->method) == expected;
}
static unsigned ns_owned(void) {
    unsigned mask = 0;
    for (unsigned i = 0; i < CHECKS; ++i)
        if (ns_matches(&checks[i], checks[i].replacement)) mask |= 1u << i;
    return mask;
}

static unsigned ns_install(void) {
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
    checks[HOME].result = ns_prepare_home();
    unsigned plan = 0;
    for (unsigned i = 0; i < CHECKS; ++i)
        if (checks[i].result == READY) plan |= 1u << i;
    if ((plan & CORE) != CORE) return 0;

    // Publish immutable originals before exposing any wrapper. Runtime swaps
    // cannot compare-and-swap. Never perform a second, racing rollback write.
    __atomic_store_n(&enabled, 0, __ATOMIC_RELEASE);
    for (unsigned j = CHECKS; j > 0; --j) {
        struct Check *p = checks + j - 1;
        if (p->result != READY) continue;
        if (!ns_matches(p, p->original) ||
            method_setImplementation(p->method, p->replacement) != p->original ||
            !ns_matches(p, p->replacement)) {
            p->result = CHANGED;
            break;
        }
        p->result = INERT;
    }
    unsigned mask = ns_owned();
    if (mask != plan || checks[WORKSPACE].result != INERT) {
        for (unsigned i = 0; i < CHECKS; ++i)
            if (checks[i].result == INERT && !(mask & (1u << i))) checks[i].result = CHANGED;
        return 0;
    }
    for (unsigned i = 0; i < CHECKS; ++i)
        if (checks[i].result == INERT) checks[i].result = ACTIVE;
    __atomic_store_n(&enabled, plan, __ATOMIC_RELEASE);
    return plan;
}
#endif
