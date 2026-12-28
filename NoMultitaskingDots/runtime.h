// Declarations of the public Objective-C runtime functions used by the tweak.
// Both target ABIs are 64-bit Apple iOS, where BOOL is C _Bool.
typedef struct objc_object *id;
typedef struct objc_class *Class;
typedef struct objc_selector *SEL;
typedef struct objc_method *Method;
typedef void (*IMP)(void);
extern Class objc_lookUpClass(const char *);
extern Class class_getSuperclass(Class);
extern Class object_getClass(id);
extern int pthread_main_np(void);
extern SEL sel_registerName(const char *);
extern Method class_getInstanceMethod(Class, SEL);
extern IMP method_getImplementation(Method);
extern IMP method_setImplementation(Method, IMP);
extern const char *method_getTypeEncoding(Method);
extern _Bool class_addMethod(Class, SEL, IMP, const char *);

// dispatch_get_main_queue() is inline in the platform headers.
extern struct dispatch_queue_s _dispatch_main_q;
extern void dispatch_async_f(struct dispatch_queue_s *, void *, void (*)(void *));
