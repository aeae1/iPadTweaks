// The system unpin recognizer can start a window drag even if the dots are
// hidden. Decline that specific gesture. Do not replace UIKit hit testing or
// the shared gesture recognizer delegate.
static _Bool denyUnpinTouch(id owner, SEL cmd, id recognizer, id touch) {
    (void)owner; (void)cmd; (void)recognizer; (void)touch;
    return 0;
}
static _Bool denyUnpinStart(id owner, SEL cmd, id recognizer) {
    (void)owner; (void)cmd; (void)recognizer;
    return 0;
}
static _Bool overrideLocal(Class cls, const char *name, const char *type, IMP replacement) {
    SEL selector = sel_registerName(name);
    Method m = class_getInstanceMethod(cls, selector);
    Class parent = class_getSuperclass(cls);
    if (!parent || !m || class_getInstanceMethod(parent, selector) == m ||
        !matches(m, type) || !method_getImplementation(m)) return 0;
    method_setImplementation(m, replacement);
    return 1;
}
static void suppressWindowDrag(void) {
    Class manager = objc_lookUpClass("SBFluidSwitcherGestureManager");
    if (!manager) return;
    if (!overrideLocal(manager, "_shouldSplitViewApplicationUnpinGesture:receiveTouch:",
                       "B32@0:8@16@24", (IMP)denyUnpinTouch))
        overrideLocal(manager, "_shouldBeginSplitViewApplicationUnpinGesture:",
                      "B24@0:8@16", (IMP)denyUnpinStart);
}
