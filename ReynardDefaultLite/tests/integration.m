// GNU libobjc stand-ins for the small set of platform APIs used by the adapter.
// Link with the unmodified production Platform.m and Redirect.c on Linux.
// These exercises validate dispatch and handoff, not Apple's actual behavior.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../runtime.h"
#ifdef NDEBUG
#error This test requires assertions.
#endif

extern Method class_getClassMethod(Class, SEL);
extern id class_createInstance(Class, size_t);
extern id object_dispose(id);
extern const char *object_getClassName(id);

static int onMain = 1;
int pthread_main_np(void) { return onMain; }
struct dispatch_queue_s { int placeholder; } _dispatch_main_q;
static void (*queued)(void *);
void dispatch_async_f(struct dispatch_queue_s *q, void *ctx, void (*f)(void *)) {
    assert(q == &_dispatch_main_q && !ctx && f && !queued);
    queued = f;
}

static const char *scenario;
static int is(const char *s) { return !strcmp(scenario, s); }
static const char *const safari = "com.apple.mobilesafari";
static const char *const reynard = "com.minh-ton.Reynard";
static id heap[512];
static unsigned used;
static int throwTarget, throwOptions, throwSetter, throwDictionary, throwAbsolute;
static unsigned proxyQueries, changes, originals, nestedOriginals;

__attribute__((objc_root_class))
@interface MockRoot { Class isa; }
+ (id)make;
+ (_Bool)respondsToSelector:(SEL)sel;
- (_Bool)respondsToSelector:(SEL)sel;
- (_Bool)isKindOfClass:(Class)cls;
@end
@implementation MockRoot
+ (id)make {
    assert(used < sizeof(heap)/sizeof(heap[0]));
    id obj = class_createInstance(self, 0);
    assert(obj);
    heap[used++] = obj;
    return obj;
}
+ (_Bool)respondsToSelector:(SEL)sel {
    return class_getClassMethod(self,sel) != 0;
}
- (_Bool)respondsToSelector:(SEL)sel {
    return class_getInstanceMethod(objc_lookUpClass(object_getClassName(self)),sel) != 0;
}
- (_Bool)isKindOfClass:(Class)cls {
    for (Class a = objc_lookUpClass(object_getClassName(self)); a; a = class_getSuperclass(a))
        if (a == cls) return 1;
    return 0;
}
@end

@interface NSString : MockRoot { const char *value; }
+ (id)stringWithUTF8String:(const char *)s;
- (const char *)UTF8String;
@end
@implementation NSString
+ (id)stringWithUTF8String:(const char *)s {
    NSString *o = [self make];
    o->value = s;
    return o;
}
- (const char *)UTF8String { return value; }
@end
@interface ConcreteString : NSString @end
@implementation ConcreteString @end
static id str(const char *s) { return [ConcreteString stringWithUTF8String:s]; }

@interface NSURL : MockRoot { @public id text; }
- (id)absoluteString;
@end
@implementation NSURL
- (id)absoluteString {
    if (throwAbsolute) @throw self;
    return text;
}
@end
static NSURL *address(const char *s) {
    NSURL *o = [NSURL make];
    o->text = str(s);
    return o;
}

@interface NSDictionary : MockRoot { @public id payload; }
- (id)objectForKey:(id)key;
@end
@implementation NSDictionary
- (id)objectForKey:(id)key {
    assert(!strcmp([key UTF8String],"__PayloadURL"));
    if (throwDictionary) @throw self;
    return payload;
}
@end
@interface ConcreteDictionary : NSDictionary @end
@implementation ConcreteDictionary @end

@interface LSApplicationProxy : MockRoot
+ (id)applicationProxyForIdentifier:(id)identifier;
- (id)bundleURL;
- (id)bundleIdentifier;
@end
@implementation LSApplicationProxy
+ (id)applicationProxyForIdentifier:(id)identifier {
    ++proxyQueries;
    assert(!strcmp([identifier UTF8String],reynard));
    if (is("no-app")) return 0;
    if (is("incomplete-proxy")) return [MockRoot make];
    if (is("proxy-throws")) @throw [MockRoot make];
    return [self make];
}
- (id)bundleURL { return is("no-bundle-url") ? 0 : address("file:///Reynard.app"); }
- (id)bundleIdentifier { return str(is("wrong-id") ? "example.other.app" : reynard); }
@end

@interface OptionsWithDictionary : MockRoot { @public id fields; }
- (id)dictionary;
@end
@implementation OptionsWithDictionary
- (id)dictionary { return fields; }
@end
@interface FBSOpenApplicationOptions : OptionsWithDictionary { @public id direct; }
- (id)url;
@end
@implementation FBSOpenApplicationOptions
- (id)url {
    if (throwOptions) @throw self;
    return direct;
}
@end

@interface FBSystemServiceOpenApplicationRequest : MockRoot {
    @public id target, seenTarget, seenOptions;
}
- (void)setOptions:(id)opts;
- (void)setBundleIdentifier:(id)value;
- (id)bundleIdentifier;
@end
static FBSystemServiceOpenApplicationRequest *nested;
static id nestedOptions;
@implementation FBSystemServiceOpenApplicationRequest
- (id)bundleIdentifier {
    if (throwTarget) @throw self;
    return target;
}
- (void)setBundleIdentifier:(id)value {
    assert(!strcmp([value UTF8String],reynard));
    if (throwSetter) @throw self;
    ++changes;
    assert(changes == 1);
    if (nested) [nested setOptions:nestedOptions];
    target = value;
}
- (void)setOptions:(id)opts {
    if (self == nested) ++nestedOriginals;
    else ++originals;
    seenTarget = target;
    seenOptions = opts;
}
@end

static unsigned cases;
static void check(id target, id options, _Bool expectRedirect) {
    FBSystemServiceOpenApplicationRequest *req = [FBSystemServiceOpenApplicationRequest make];
    req->target = target;
    changes = originals = nestedOriginals = 0;
    [req setOptions:options];
    assert(originals == 1 && changes == expectRedirect);
    assert(req->seenOptions == options && req->seenTarget == req->target);
    if (expectRedirect) assert(!strcmp([req->target UTF8String],reynard));
    else assert(req->target == target);
    if (nested) {
        assert(nestedOriginals == 1 && nested->seenOptions == nestedOptions);
        assert(!strcmp([nested->seenTarget UTF8String],safari));
    } else assert(!nestedOriginals);
    ++cases;
}

int main(int argc, char **argv) {
    assert(argc==2);
    scenario=argv[1];
    assert(queued);
    Method m = class_getInstanceMethod(objc_lookUpClass("FBSystemServiceOpenApplicationRequest"),
                                       sel_registerName("setOptions:"));
    assert(m && !strcmp(method_getTypeEncoding(m),"v24@0:8@16"));
    IMP before = method_getImplementation(m);
    if (is("off-main-start")) onMain=0;
    queued(0);
    onMain=1;
    _Bool active=is("normal");
    assert((method_getImplementation(m) != before) == active);
    assert(isAvailable()==active);

    FBSOpenApplicationOptions *opts = [FBSOpenApplicationOptions make];
    id browser = str(safari);
    const char *link = "https://example.org/a%2Fb?q=x%20y&part=2#fragment";
    NSURL *originalLink = address(link);
    opts->direct = originalLink;
    check(browser,opts,active);
    if (active) {
        assert(opts->direct == originalLink && [originalLink->text UTF8String] == link);
        check(str("com.apple.mobilesafari.other"),opts,0);
        check(str("com.apple.SafariViewService"),opts,0);
        check(str("org.mozilla.ios.Firefox"),opts,0);
        check(str(reynard),opts,0);
        check([MockRoot make],opts,0);
        check(0,opts,0);
        check(browser,0,0);
        check(browser,[MockRoot make],0);
        onMain=0; check(browser,opts,0); onMain=1;
        throwOptions=1; check(browser,opts,0); throwOptions=0;
        throwTarget=1; check(browser,opts,0); throwTarget=0;
        throwSetter=1; check(browser,opts,0); throwSetter=0;
        throwAbsolute=1; check(browser,opts,0); throwAbsolute=0;
        check(browser,opts,1);
        nested=[FBSystemServiceOpenApplicationRequest make];
        nested->target=browser; nestedOptions=opts;
        check(browser,opts,1); nested=0;
        check(browser,opts,1);
        opts->direct=str("HTTP://Example.org:8080/"); check(browser,opts,1);
        opts->direct=str("reynard://open?url=https://example.org"); check(browser,opts,0);
        opts->direct=address("mailto:test@example.org"); check(browser,opts,0);
        opts->direct=[MockRoot make]; check(browser,opts,0);
        opts->direct=0; check(browser,opts,0);
        opts->fields=[MockRoot make]; check(browser,opts,0);
        ConcreteDictionary *dict=[ConcreteDictionary make];
        opts->fields=dict; check(browser,opts,0);
        dict->payload=originalLink; check(browser,opts,1);
        dict->payload=str(link); check(browser,opts,1);
        throwDictionary=1; check(browser,opts,0); throwDictionary=0;
        OptionsWithDictionary *fallback=[OptionsWithDictionary make];
        fallback->fields=dict; check(browser,fallback,1);
        opts->direct=address("file:///index.html"); check(browser,opts,0);
        opts->direct=0; dict->payload=[MockRoot make]; check(browser,opts,0);
        dict->payload=address("https://"); check(browser,opts,0);
        dict->payload=address(link); check(browser,opts,1);
    }
    assert(proxyQueries == (is("off-main-start") ? 0u : 1u));
    printf("PASS %s (%u handoffs)\n", scenario, cases);
    while (used) object_dispose(heap[--used]);
    return 0;
}
