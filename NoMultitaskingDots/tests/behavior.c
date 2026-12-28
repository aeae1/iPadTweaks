// Run each case in its own process with GNU libobjc. No UIKit or device needed.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define NMD_TEST
#include "../NoMultitaskingDots.c"

extern Class objc_allocateClassPair(Class, const char *, size_t);
extern void objc_registerClassPair(Class);
extern id class_createInstance(Class, size_t);
extern id object_dispose(id);
extern IMP class_getMethodImplementation(Class, SEL);
extern const char *object_getClassName(id);

// The GNU runtime normally declares object_getClass as an inline function.
Class object_getClass(id v) { return v ? objc_lookUpClass(object_getClassName(v)) : 0; }
static int mainThread = 1;
int pthread_main_np(void) { return mainThread; }

struct dispatch_queue_s { int placeholder; } _dispatch_main_q;
static void (*queued)(void *);
static void *queuedContext;
void dispatch_async_f(struct dispatch_queue_s *q, void *ctx, void (*fn)(void *)) {
    assert(q == &_dispatch_main_q && fn && !queued);
    queued = fn;
    queuedContext = ctx;
}
static void drainQueue(void) {
    assert(queued);
    void (*fn)(void *) = queued;
    queued = 0;
    fn(queuedContext);
    assert(!queued);
}

typedef void (*SendMove)(id, SEL);
typedef void (*SendFlag)(id, SEL, _Bool);
typedef struct { double x, y; } TestPoint;
typedef id (*SendHit)(id, SEL, TestPoint, id);
static SEL sMove, sWindow, sHide, sEnable, sHit;
static id instance;
static _Bool concealed, enabled, attached, rivalMode;
static unsigned moveCount, hideCount, setterDepth, peakDepth;
static const char *scenario;

static _Bool testIs(const char *name) { return !strcmp(scenario, name); }
static Class makeClass(Class parent, const char *name) {
    Class c = objc_allocateClassPair(parent, name, 0);
    assert(c);
    objc_registerClassPair(c);
    return c;
}
static void recordMove(id v, SEL s) {
    assert(v == instance && s == sMove);
    moveCount++;
}
static id modelWindow(id v, SEL s) {
    assert(v == instance && s == sWindow);
    return attached ? v : 0;
}
static void recordHidden(id v, SEL s, _Bool value) {
    assert(v == instance && s == sHide && moveCount > 0);
    setterDepth++;
    assert(setterDepth <= 2);  // Stop at the first unexpected re-entry.
    if (peakDepth < setterDepth) peakDepth = setterDepth;
    hideCount++;
    concealed = value;
    if (testIs("nested") && value) {
        SendMove move = (SendMove)class_getMethodImplementation(object_getClass(v), sMove);
        move(v,sMove);
    }
    if (rivalMode && value) {
        // Simulate a pre-existing inherited hook which wants this view visible.
        SendFlag request = (SendFlag)class_getMethodImplementation(object_getClass(v), s);
        request(v, s, 0);
    }
    setterDepth--;
}
static void recordEnabled(id v, SEL s, _Bool value) {
    assert(v == instance && s == sEnable);
    enabled = value;
}
static id modelHit(id v, SEL s, TestPoint p, id event) {
    assert(v == instance && s == sHit && p.x == 512 && p.y == 10 && !event);
    return attached && !concealed && enabled ? v : 0;
}

static void exerciseView(Class c, _Bool shouldHide, unsigned repetitions) {
    instance = class_createInstance(c, 0);
    assert(instance && object_getClass(instance) == c);
    SendMove notify = (SendMove)class_getMethodImplementation(c, sMove);
    SendFlag request = (SendFlag)class_getMethodImplementation(c, sHide);
    SendFlag enable = (SendFlag)class_getMethodImplementation(c, sEnable);
    SendHit hit = (SendHit)class_getMethodImplementation(c, sHit);
    assert((IMP)request == (IMP)recordHidden && (IMP)hit == (IMP)modelHit);
    assert((IMP)enable == (IMP)recordEnabled);
    const TestPoint spot = {512, 10};
    for (unsigned n = 0; n < repetitions; ++n) {
        attached = !testIs("detached");
        enabled = 1;
        concealed = 0;
        moveCount = hideCount = setterDepth = peakDepth = 0;
        notify(instance, sMove);
        assert(moveCount == 1u + (testIs("nested") && shouldHide && attached) && enabled && !setterDepth);
        unsigned expected = (shouldHide && attached) ? (rivalMode ? 2u : 1u) : 0u;
        assert(hideCount == expected && peakDepth == expected);
        assert(concealed == (shouldHide && attached && !rivalMode));
        assert(hit(instance, sHit, spot, 0) == (attached && !concealed ? instance : 0));
        request(instance, sHide, 0);
        assert(!concealed && hideCount == expected + 1);
        enable(instance, sEnable, 0);
        assert(!hit(instance, sHit, spot, 0));
        enable(instance, sEnable, 1);
        assert(enabled && !concealed && hit(instance, sHit, spot, 0) == (attached ? instance : 0));
        attached = 0;
        notify(instance, sMove);
        assert(moveCount == 2u + (testIs("nested") && shouldHide) && hideCount == expected + 1 && !concealed);
    }
    object_dispose(instance);
    instance = 0;
}

int main(int argc, char **argv) {
    assert(argc == 2);
    scenario = argv[1];
    rivalMode = testIs("rival");
    sMove = sel_registerName("didMoveToWindow");
    sWindow = sel_registerName("window");
    sHide = sel_registerName("setHidden:");
    sEnable = sel_registerName("setUserInteractionEnabled:");
    sHit = sel_registerName("hitTest:withEvent:");
    Class root = makeClass(0, "TestRoot");
    Class ui = makeClass(root, "UIView");
    Class pass = makeClass(ui, "SBFTouchPassThroughView");
    assert(class_addMethod(ui, sMove, (IMP)recordMove, "v16@0:8"));
    assert(class_addMethod(ui, sHide, (IMP)recordHidden, testIs("bad-type") ? "v20@0:8i16" : "v20@0:8B16"));
    if (!testIs("missing-window")) assert(class_addMethod(ui, sWindow, (IMP)modelWindow, "@16@0:8"));
    assert(class_addMethod(ui, sEnable, (IMP)recordEnabled, "v20@0:8B16"));
    assert(class_addMethod(pass, sHit, (IMP)modelHit, "@40@0:8{CGPoint=dd}16@32"));
    if (testIs("late-load")) installDotsTweak();
    Class target = 0;
    if (!testIs("no-target"))
        target = makeClass(testIs("wrong-base") ? ui : pass, "_SBTopAffordanceView");
    if (!testIs("no-dots")) makeClass(ui, "SBTopAffordanceDotsView");
    if (testIs("existing-override")) assert(class_addMethod(target, sMove, (IMP)recordMove, "v16@0:8"));
    if (testIs("local-setter")) assert(class_addMethod(target, sHide, (IMP)recordHidden, "v20@0:8B16"));
    if (testIs("local-window")) assert(class_addMethod(target, sWindow, (IMP)modelWindow, "@16@0:8"));
    Class sibling = makeClass(pass, "UnrelatedControl");
    SEL watch[] = {sMove, sHide, sWindow, sEnable, sHit};
    Method before[5] = {0};
    if (target) for (int j = 0; j < 5; ++j) before[j] = class_getInstanceMethod(target, watch[j]);
    if (!testIs("late-load")) installDotsTweak();
    if (target) assert(class_getInstanceMethod(target, sMove) == before[0]);
    if (testIs("off-main-load")) mainThread = 0;
    drainQueue();
    if (testIs("off-main-callback")) mainThread = 0;
    if (testIs("duplicate")) {installDotsTweak(); drainQueue();}
    _Bool activeCase = testIs("normal") || testIs("detached") || testIs("late-load") || rivalMode || testIs("stress") || testIs("duplicate") || testIs("off-main-callback") || testIs("nested") || testIs("subclass") || testIs("late-setter");
    if (target) {
        assert((class_getInstanceMethod(target, sMove) != before[0]) == activeCase);
        for (int j = 1; j < 5; ++j) assert(class_getInstanceMethod(target, watch[j]) == before[j]);
        if (!testIs("wrong-base") && !testIs("bad-type"))
        {
            if (testIs("late-setter")) assert(class_addMethod(target,sHide,(IMP)recordHidden,"v20@0:8B16"));
            exerciseView(target,activeCase && mainThread && !testIs("late-setter"),testIs("stress") ? 100000 : 4);
            if (testIs("subclass")) exerciseView(makeClass(target,"DifferentView"),0,4);
        }
    }
    if (!testIs("bad-type")) {
        exerciseView(pass, 0, 4);
        exerciseView(sibling, 0, 4);
    }
    printf("PASS %s\n", scenario);
    return 0;
}
