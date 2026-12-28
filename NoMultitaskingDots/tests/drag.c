// Exercise the production registration on the host Objective-C runtime.
#define main oldCases
#include "behavior.c"
#undef main

typedef _Bool (*Receive)(id, SEL, id, id);
typedef _Bool (*Begin)(id, SEL, id);
static _Bool allowTouch(id v, SEL s, id g, id t) {
    (void)v; (void)s; (void)g; (void)t;
    return 1;
}
static _Bool allowStart(id v, SEL s, id g) {
    (void)v; (void)s; (void)g;
    return 1;
}

int main(int argc,char **argv) {
    assert(argc == 2);
    scenario=argv[1];
    Class owner = makeClass(0,"ParentGestureManager");
    Class cls = makeClass(owner,"SBFluidSwitcherGestureManager");
    SEL receive = sel_registerName("_shouldSplitViewApplicationUnpinGesture:receiveTouch:");
    SEL begin = sel_registerName("_shouldBeginSplitViewApplicationUnpinGesture:");
    SEL other = sel_registerName("_shouldSceneResizeGesture:receiveTouch:");
    assert(class_addMethod(owner,other,(IMP)allowTouch,"B32@0:8@16@24"));
    if (!testIs("fallback"))
        assert(class_addMethod(testIs("inherited")?owner:cls, receive,(IMP)allowTouch,
            testIs("different")?"@32@0:8@16@24":"B32@0:8@16@24"));
    if (testIs("normal") || testIs("fallback"))
        assert(class_addMethod(cls,begin,(IMP)allowStart,"B24@0:8@16"));
    suppressWindowDrag();
    id obj=class_createInstance(cls,0);
    assert(((Receive)class_getMethodImplementation(cls,other))(obj,other,0,0));
    if (testIs("normal") || testIs("fallback"))
        assert(((Begin)class_getMethodImplementation(cls,begin))(obj,begin,0) == testIs("normal"));
    if (testIs("normal"))
        assert(!((Receive)class_getMethodImplementation(cls,receive))(obj,receive,0,0));
    if (testIs("inherited") || testIs("different"))
        assert(class_getMethodImplementation(cls,receive)==(IMP)allowTouch);
    object_dispose(obj);
    printf("PASS drag %s\n",scenario);
}
