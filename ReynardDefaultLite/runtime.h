#pragma once
#ifndef __OBJC__
typedef struct objc_object *id;
typedef struct objc_class *Class;
typedef struct objc_selector *SEL;
#endif
typedef struct objc_method *Method;
typedef void (*IMP)(void);
extern int pthread_main_np(void);
extern Class objc_lookUpClass(const char *);
extern Class class_getSuperclass(Class);
extern SEL sel_registerName(const char *);
extern Method class_getInstanceMethod(Class, SEL);
extern IMP method_getImplementation(Method);
extern IMP method_setImplementation(Method, IMP);
extern const char *method_getTypeEncoding(Method);
extern struct dispatch_queue_s _dispatch_main_q;
extern void dispatch_async_f(struct dispatch_queue_s *, void *, void (*)(void *));
_Bool webAddress(const char *);
_Bool readTarget(id);
_Bool containsWebLink(id);
_Bool isAvailable(void);
void setReynard(id);
void prepareBrowser(void);
