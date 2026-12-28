// Safari-bound HTTP(S) handoff for SpringBoard on iPadOS 15.
#include "runtime.h"

static void (*originalOptions)(id, SEL, id);
static _Bool routing;

static _Bool prefix(const unsigned char *s, const char *p) {
    while (*p) {
        unsigned char c = *s++;
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c != (unsigned char)*p++) return 0;
    }
    return 1;
}

// Only inspect the scheme and presence of an authority. Leave the URL intact.
_Bool webAddress(const char *address) {
    if (!address) return 0;
    const unsigned char *s = (const unsigned char *)address;
    if (prefix(s, "https://")) s += 8;
    else if (prefix(s, "http://")) s += 7;
    else return 0;
    if (!*s || *s == '/' || *s == '#' || *s == '?' || *s == ':' || *s == '@') return 0;
    for (const unsigned char *p = s; *p && *p != '/' && *p != '?' && *p != '#'; ++p)
        if (*p == '@') return 0;
    for (; *s; ++s)
        if (*s <= 32 || *s == 127 || *s == '\\') return 0;
    return 1;
}

static void handleOptions(id req, SEL cmd, id opts) {
    if (req && opts && pthread_main_np() && !routing) {
        routing = 1;
        if (isAvailable() && readTarget(req) && containsWebLink(opts))
            setReynard(req);
        routing = 0;
    }
    originalOptions(req, cmd, opts);
}

#ifndef RDL_TEST
static _Bool matches(Method m, const char *signature) {
    const char *s = m ? method_getTypeEncoding(m) : 0;
    if (!s) return 0;
    while (*s && *s == *signature) { ++s; ++signature; }
    return *s == *signature;
}
static void registerRedirect(void *context) {
    (void)context;
    if (!pthread_main_np() || originalOptions) return;
    Class cls = objc_lookUpClass("FBSystemServiceOpenApplicationRequest");
    if (!cls || !objc_lookUpClass("FBSOpenApplicationOptions")) return;
    SEL sel = sel_registerName("setOptions:");
    Method m = class_getInstanceMethod(cls, sel);
    Class parent = class_getSuperclass(cls);
    if (!m || !parent || class_getInstanceMethod(parent, sel) == m ||
        !matches(m, "v24@0:8@16") ||
        !matches(class_getInstanceMethod(cls,sel_registerName("bundleIdentifier")), "@16@0:8") ||
        !matches(class_getInstanceMethod(cls,sel_registerName("setBundleIdentifier:")), "v24@0:8@16")) return;
    prepareBrowser();
    if (!isAvailable()) return;
    IMP current = method_getImplementation(m);
    if (!current || current == (IMP)handleOptions) return;
    originalOptions = (void (*)(id, SEL, id))current;
    method_setImplementation(m, (IMP)handleOptions);
}
__attribute__((constructor)) static void start(void) {
    dispatch_async_f(&_dispatch_main_q, 0, registerRedirect);
}
#endif
