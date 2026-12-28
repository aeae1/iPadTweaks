// Experimental iPadOS 15 SpringBoard customization. Only one class-local change.
#include "runtime.h"

typedef void (*Move)(id, SEL);
typedef id (*Window)(id, SEL);
typedef void (*SetHidden)(id, SEL, _Bool);

static Class target;
static SEL windowSEL, hideSEL;
static Move previousMove;
static _Bool changing;

static _Bool matches(Method m, const char *expected) {
    const char *type = m ? method_getTypeEncoding(m) : 0;
    if (!type) return 0;
    while (*type && *type == *expected) { ++type; ++expected; }
    return *type == *expected;
}

static Method inherited(Class cls, Class parent, SEL selector, const char *types) {
    Method local = class_getInstanceMethod(cls, selector);
    Method base = class_getInstanceMethod(parent, selector);
    if (!local || local != base || !matches(local, types)) return 0;
    return local;
}

static void onMove(id view, SEL cmd) {
    previousMove(view, cmd);
    if (!pthread_main_np() || changing || object_getClass(view) != target) return;
    changing = 1;
    // Look up the current inherited methods, and skip if another tweak has
    // since installed an override on this class. No setter is replaced.
    Class parent = class_getSuperclass(target);
    Method wm = inherited(target, parent, windowSEL, "@16@0:8");
    Window getWindow = wm ? (Window)method_getImplementation(wm) : 0;
    if (getWindow && getWindow(view, windowSEL)) {
        Method hm = inherited(target, parent, hideSEL, "v20@0:8B16");
        SetHidden hide = hm ? (SetHidden)method_getImplementation(hm) : 0;
        if (hide) hide(view, hideSEL, 1);
    }
    changing = 0;
}

#include "Drag.inc"

static void registerView(void *unused) {
    (void)unused;
    if (!pthread_main_np() || previousMove) return;
    Class cls = objc_lookUpClass("_SBTopAffordanceView");
    Class pass = objc_lookUpClass("SBFTouchPassThroughView");
    Class ui = objc_lookUpClass("UIView");
    if (!cls || !pass || !ui || !objc_lookUpClass("SBTopAffordanceDotsView")) return;
    if (class_getSuperclass(cls) != pass || class_getSuperclass(pass) != ui) return;
    SEL move = sel_registerName("didMoveToWindow");
    windowSEL = sel_registerName("window");
    hideSEL = sel_registerName("setHidden:");
    Method m = inherited(cls, pass, move, "v16@0:8");
    if (!m || !inherited(cls, pass, windowSEL, "@16@0:8") ||
        !inherited(cls, pass, hideSEL, "v20@0:8B16")) return;
    target = cls;
    previousMove = (Move)method_getImplementation(m);
    if (!previousMove) return;
    // Leave existing class-local lifecycle callbacks alone.
    if (class_addMethod(cls, move, (IMP)onMove, method_getTypeEncoding(m)))
        suppressWindowDrag();
    else
        previousMove = 0;
}

#ifndef NMD_TEST
__attribute__((constructor))
#endif
static void installDotsTweak(void) {
    // Defer UI class lookup until the main queue runs. No timer or retry loop.
    dispatch_async_f(&_dispatch_main_q, 0, registerView);
}
