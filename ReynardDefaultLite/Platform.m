// Only the platform adapter deals with Objective-C objects. No preference reads,
// URL rewrites, disk writes, telemetry, or stored per-request state.
#include "runtime.h"

__attribute__((objc_root_class)) @interface RDLInterface
+ (id)stringWithUTF8String:(const char *)value;
+ (id)applicationProxyForIdentifier:(id)identifier;
+ (_Bool)respondsToSelector:(SEL)selector;
- (_Bool)respondsToSelector:(SEL)selector;
- (_Bool)isKindOfClass:(Class)type;
- (id)bundleIdentifier;
- (void)setBundleIdentifier:(id)value;
- (id)bundleURL;
- (id)url;
- (id)dictionary;
- (id)objectForKey:(id)key;
- (id)absoluteString;
- (const char *)UTF8String;
@end

static _Bool available;
static Class strings, urls, dictionaries;
static id text(const char *s) { return [strings stringWithUTF8String:s]; }
static _Bool equals(const char *s,const char *t) {
    if (!s) return 0;
    while (*s && *s == *t) { s++; t++; }
    return *s == *t;
}

void prepareBrowser(void) {
    // Check registration once, off the app-open path. If the browser is
    // installed later, respring to repeat the check.
    available = 0;
    @try {
        strings = objc_lookUpClass("NSString");
        urls = objc_lookUpClass("NSURL");
        dictionaries = objc_lookUpClass("NSDictionary");
        Class proxy = objc_lookUpClass("LSApplicationProxy");
        if (!strings || !urls || !dictionaries || !proxy ||
            ![proxy respondsToSelector:@selector(applicationProxyForIdentifier:)]) return;
        id app = [proxy applicationProxyForIdentifier:text("com.minh-ton.Reynard")];
        if ([app respondsToSelector:@selector(bundleURL)] && [app bundleURL] &&
            [app respondsToSelector:@selector(bundleIdentifier)] &&
            equals([[app bundleIdentifier] UTF8String], "com.minh-ton.Reynard"))
            available = 1;
    } @catch (id exception) { (void)exception; }
}
_Bool isAvailable(void) { return available; }
_Bool readTarget(id request) {
    @try {
        id target = [request bundleIdentifier];
        return [target isKindOfClass:strings] && equals([target UTF8String], "com.apple.mobilesafari");
    } @catch (id exception) { (void)exception; return 0; }
}
_Bool containsWebLink(id options) {
    @try {
        id value = 0;
        if ([options respondsToSelector:@selector(url)]) value = [options url];
        if (!value && [options respondsToSelector:@selector(dictionary)]) {
            id dict = [options dictionary];
            if ([dict isKindOfClass:dictionaries]) value = [dict objectForKey:text("__PayloadURL")];
        }
        if ([value isKindOfClass:urls]) value = [value absoluteString];
        return [value isKindOfClass:strings] && webAddress([value UTF8String]);
    } @catch (id exception) { (void)exception; return 0; }
}
void setReynard(id request) {
    @try {
        id target = text("com.minh-ton.Reynard");
        if (target) [request setBundleIdentifier:target];
    } @catch (id exception) { (void)exception; }
}
