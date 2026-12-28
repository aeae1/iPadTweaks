// Standalone host tests of the production routing policy with synthetic objects.
// No Apple runtime, SpringBoard, network or jailbreak required.
#include <assert.h>
#include <stdio.h>

#ifdef NDEBUG
#error This test requires assertions.
#endif
#define RDL_TEST 1
#include "../Redirect.c"

static struct objc_object { unsigned index; } testObjects[4];
static struct objc_selector { unsigned index; } testSelectors[2];

struct TestCall { id request; SEL command; id options; };
static struct TestCall expected[2];
static unsigned frame, forwarded[2], redirects[2], nestedMode;
static _Bool onMain, safariTarget, webPayload, installed;

int pthread_main_np(void) { return onMain; }

_Bool readTarget(id req) {
    assert(req && req == expected[frame].request);
    return safariTarget;
}
_Bool containsWebLink(id opts) {
    assert(opts && opts == expected[frame].options);
    return webPayload;
}
_Bool isAvailable(void) { return installed; }

static void recordOriginal(id req, SEL cmd, id opts) {
    assert(req == expected[frame].request);
    assert(cmd == expected[frame].command);
    assert(opts == expected[frame].options);
    ++forwarded[frame];
    assert(forwarded[frame] == 1);
}

static void sendOptions(unsigned level) {
    struct TestCall call = expected[level];
    handleOptions(call.request, call.command, call.options);
}

void setReynard(id req) {
    // Fail on a second redirect before any recursion can run away.
    assert(!frame && req && req == expected[0].request);
    assert(onMain && safariTarget && webPayload && installed);
    ++redirects[frame];
    assert(redirects[frame] == 1);
    if (nestedMode) {
        frame = 1;
        sendOptions(1);
        frame = 0;
    }
}

static void exercise(unsigned flags, unsigned nesting) {
    // Bits are request present, options present, main thread, Safari,
    // eligible web link, and Reynard available.
    expected[0] = (struct TestCall){
        (flags & 1) ? &testObjects[0] : 0, &testSelectors[0],
        (flags & 2) ? &testObjects[1] : 0
    };
    expected[1] = (nesting == 1) ? expected[0] :
        (struct TestCall){&testObjects[2], &testSelectors[1], &testObjects[3]};
    onMain = (flags & 4) != 0;
    safariTarget = (flags & 8) != 0;
    webPayload = (flags & 16) != 0;
    installed = (flags & 32) != 0;
    nestedMode = nesting;
    frame = forwarded[0] = forwarded[1] = redirects[0] = redirects[1] = 0;
    sendOptions(0);
    assert(forwarded[0] == 1 && forwarded[1] == (nesting != 0));
    assert(redirects[0] == (flags == 63) && redirects[1] == 0);
}

struct AddressCase { const char *address; _Bool accepted; };
static const struct AddressCase urls[] = {
    {"http://example.org", 1},
    {"HTTPS://Example.org/a?q=one%20two&lang=en#part", 1},
    {"hTtP://localhost:8080/", 1},
    {"https://[2001:db8::1]:443/a", 1},
    {"https://example.org/path?next=https%3A%2F%2Fexample.net%2F", 1},
    {"https://example.org/a%2Bb?q=%23x#section", 1},
    {"https://example.org?query", 1},
    {"https://example.org#fragment", 1},
    {"https://127.0.0.1:8443", 1},
    {NULL, 0}, {"http://user:pass@site.test", 0}, {"https://user@/path", 0},
    {"https://:8443", 0}, {"https://example.org/@me", 1}, {"https://a.test?b=x@y", 1},
    {"https://a.test\\p", 0}, {"", 0}, {"h", 0}, {"http", 0}, {"http:", 0}, {"http:/", 0},
    {"http://", 0}, {"https://", 0}, {"https:///path", 0},
    {"http://?empty", 0}, {"HTTPS://#empty", 0},
    {"//example.org", 0}, {"https:example.org", 0},
    {" http://example.org", 0}, {"https:// example.org", 0},
    {"https://example.org/path with space", 0}, {"https://example.org\t", 0},
    {"http://example.org/\nnext", 0}, {"https://exa\rmple.org", 0},
    {"http://example.org/\x01", 0}, {"https://example.org/\x7f", 0},
    {"httpx://example.org", 0}, {"file:///private/file", 0},
    {"data:text/plain,example", 0}, {"mailto:user@example.org", 0},
    {"javascript:void(0)", 0}, {"tel:5551234", 0},
    {"ftp://example.org", 0}, {"reynard://open?url=https://example.org", 0},
    {"prefs:root=General", 0}, {"about:blank", 0}
};

int main(void) {
    originalOptions = recordOriginal;
    size_t count = sizeof urls / sizeof urls[0];
    for (size_t i = 0; i < count; ++i) {
        if (webAddress(urls[i].address) != urls[i].accepted) {
            fprintf(stderr, "Unexpected URL policy result for case %zu\n", i);
            return 1;
        }
    }
    printf("PASS %zu URL policy cases\n", count);
    for (unsigned flags = 0; flags < 64; ++flags) exercise(flags, 0);
    puts("PASS all 64 routing combinations with exact forwarding");
    exercise(63, 1); // The same request calls back during the redirect.
    exercise(63, 2); // A different eligible request opens inside the redirect.
    exercise(63, 0); // The guard must be cleared for the next regular request.
    puts("PASS nested same and different requests, plus guard reset");
    for (unsigned i = 0; i < 100000; ++i)
        exercise((i & 1) ? 63 : (i >> 1) % 63, (i & 1) ? (i >> 1) % 3 : 0);
    puts("PASS 100000 simulated opens");
    return 0;
}
