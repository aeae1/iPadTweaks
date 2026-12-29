// Built only for iPad13,4..7 on 19C56. No device preferences are changed.
#include "Platform.h"
static const char *ns_origin(IMP implementation);
static void ns_hit(unsigned);
#include "Policy.h"
#ifndef NS_MOCK_FILES
#include "FileLog.h"
#endif

// Emit only a short category, never an installation path or address.
static const char *ns_origin(IMP implementation) {
    NSImage image;
    if (!implementation || !dladdr((const void *)implementation, &image) || !image.image)
        return "unknown";
    if (ns_equal(image.image, "/System/Library/PrivateFrameworks/SpringBoard.framework/SpringBoard"))
        return "springboard";
    if (ns_equal(image.image, "/System/Library/PrivateFrameworks/UIKitCore.framework/UIKitCore"))
        return "uikit";
    if (ns_equal(image.image, "/System/Library/AccessibilityBundles/GAXSpringboardServer.bundle/GAXSpringboardServer"))
        return "guided-access";
    return "other";
}

static int ns_model(void) {
    char model[32] = {0};
    unsigned long n = sizeof model;
    if (sysctlbyname("hw.machine", model, &n, 0, 0) || !n || n >= sizeof model) return 0;
    return ns_equal(model,"iPad13,4") || ns_equal(model,"iPad13,5") ||
           ns_equal(model,"iPad13,6") || ns_equal(model,"iPad13,7");
}

static int ns_build(void) {
    char version[32] = {0};
    unsigned long n = sizeof version;
    return !sysctlbyname("kern.osversion", version, &n, 0, 0) &&
           n && n < sizeof version && ns_equal(version, "19C56");
}

static Queue writer;
static unsigned calls[CHECKS + 1], pending, recording, owned;
static int started;
_Static_assert(__atomic_always_lock_free(sizeof(unsigned), 0), "Needs lock-free counters");

static const char *ns_result(enum Result status) {
    switch (status) {
        case UNCHECKED: return "unchecked";
        case NO_CLASS: return "no-class";
        case BAD_PARENT: return "bad-parent";
        case MISSING: return "missing";
        case INHERITED: return "inherited";
        case BAD_ABI: return "wrong-type";
        case FOREIGN: return "non-native";
        case READY: return "ready";
        case CHANGED: return "changed";
        case ACTIVE: return "installed";
        case INERT: return "inert";
    }
    return "unknown";
}

// All formatting and file access are confined to this one serial queue.
// A begin event may precede completion of the preflight. Do not read checks
// there. Subsequent events are queued only after registration has finished.
static void ns_record(void *context) {
    const char *stage = context;
    char line[768];
    long now = time(0);
    int pid = getpid();
    int n;
    if (ns_equal(stage, "begin")) {
        n = snprintf(line, sizeof line, "v=0.2.0 schema=2 epoch=%ld pid=%d stage=begin\n", now, pid);
    } else {
        unsigned count[CHECKS + 1];
        for (unsigned i = 0; i <= CHECKS; ++i)
            count[i] = __atomic_load_n(&calls[i], __ATOMIC_RELAXED);
        n = snprintf(line, sizeof line,
            "v=0.2.0 schema=2 epoch=%ld pid=%d stage=%s workspace=%s grid=%s slide=%s unpin=%s"
            " home=%s slide_origin=%s enabled=0x%x last_owned=0x%x workspace_reads=%u"
            " grid_checks=%u slide_checks=%u unpin_checks=%u home_created=%u home_hidden=%u\n",
            now, pid, stage, ns_result(checks[0].result), ns_result(checks[1].result),
            ns_result(checks[2].result), ns_result(checks[3].result), ns_result(checks[4].result),
            slide_origin ? slide_origin : "unchecked", __atomic_load_n(&enabled, __ATOMIC_ACQUIRE),
            __atomic_load_n(&owned, __ATOMIC_RELAXED), count[0], count[1], count[2], count[3],
            count[HOME], count[HOME_HIDDEN]);
    }
    if (n < 1 || (unsigned)n >= sizeof line || !ns_append_line(line, (unsigned)n)) {
        // Do not keep retrying a blocked log path from a hot UI callback.
        __atomic_store_n(&recording, 0, __ATOMIC_RELEASE);
        if (n > 0 && (unsigned)n < sizeof line)
            syslog(5, "NoSplit file unavailable: %s", line);
    } else if (ns_equal(stage, "active") || ns_equal(stage, "partial")) {
        // The writer arms activity reporting only after a successful open.
        __atomic_store_n(&recording, 1, __ATOMIC_RELEASE);
    }
}

static void ns_flush(void *unused) {
    (void)unused;
    __atomic_store_n(&pending, 0, __ATOMIC_RELEASE);
    ns_record("activity");
}

// Only the first query in an occupied ten-second window schedules work.
// No file reads, user objects, blocking operations or permanent polling.
static void ns_hit(unsigned i) {
    __atomic_fetch_add(&calls[i], 1u, __ATOMIC_RELAXED);
    if (!__atomic_load_n(&recording, __ATOMIC_ACQUIRE) ||
        __atomic_load_n(&pending, __ATOMIC_RELAXED)) return;
    if (!__atomic_exchange_n(&pending, 1, __ATOMIC_ACQ_REL))
        dispatch_after_f(dispatch_time(0, SECONDS(10)), writer, 0, ns_flush);
}

static void ns_verify(void *unused) {
    (void)unused;
    unsigned mask = ns_owned();
    __atomic_store_n(&owned, mask, __ATOMIC_RELAXED);
    dispatch_async_f(writer, mask == __atomic_load_n(&enabled, __ATOMIC_ACQUIRE) ? "verify" : "superseded", ns_record);
}

static void ns_start(void *unused) {
    (void)unused;
    if (!pthread_main_np() || started || !ns_equal(getprogname(), "SpringBoard")) return;
    started = 1;
    writer = dispatch_queue_create("local.ipad.nosplit.logs", 0);
    if (writer) dispatch_async_f(writer, "begin", ns_record);
    const char *stage = "unsupported-model";
    unsigned ok = 0;
    if (ns_model()) {
        stage = "unsupported-build";
        if (ns_build()) {
            ok = ns_install();
            stage = ok == ALL ? "active" : ok ? "partial" : "skipped";
            __atomic_store_n(&owned, ns_owned(), __ATOMIC_RELAXED);
        }
    }
    if (!writer) return;
    dispatch_async_f(writer, (void *)stage, ns_record);
    if (ok) {
        dispatch_after_f(dispatch_time(0, SECONDS(30)), &_dispatch_main_q, 0, ns_verify);
    }
}

#ifndef NS_TEST
__attribute__((constructor))
#endif
static void ns_load(void) {
    dispatch_async_f(&_dispatch_main_q, 0, ns_start);
}
