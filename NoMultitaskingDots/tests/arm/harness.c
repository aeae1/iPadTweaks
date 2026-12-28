#include "runtime.h"
struct dispatch_queue_s {int q;} _dispatch_main_q;
struct objc_class {int v;} ui, pass, top, dots;
struct objc_selector {int v;} move, win, hide;
struct objc_method {IMP func;const char *sig;} m, w, h;
struct objc_object {int v;} obj;
static void (*async_cb)(void *);
static int failed, mode, calls, hides, attached, depth, active, mainThread, ownSetter;
static IMP callback;
typedef void (*Action)(id,SEL);
Class object_getClass(id v){return v==&obj ? &top:0;}
int pthread_main_np(void){return mainThread;}
Class objc_lookUpClass(const char *s) {
 if(*s=='_') return &top;
 if(*s=='U') return &ui;
 if(*s=='S' && s[2]=='F' && s[3]=='l') return 0;
 if(*s=='S') return s[2]=='F' ? &pass:&dots;
 failed=1;return 0;
}
Class class_getSuperclass(Class c){return c==&top?&pass:c==&pass?&ui:0;}
SEL sel_registerName(const char *s){return *s=='d'? &move:*s=='s'?&hide:&win;}
Method class_getInstanceMethod(Class c, SEL s){if(c!=&top && c!=&pass)failed=2;
 if(s==&move)return &m;
 if(s==&win)return &w;
 if(s==&hide)return ownSetter && c==&top ? &w:&h;
 failed=3;return 0;}
IMP method_setImplementation(Method a, IMP f){IMP old=a->func;a->func=f;return old;}
IMP method_getImplementation(Method a){return a->func;}
const char *method_getTypeEncoding(Method a){return a->sig;}
_Bool class_addMethod(Class c,SEL s,IMP f,const char *sig){
 if (s!=&move || c!=&top || callback || sig!=m.sig) failed=4;
 callback=f;return 1;
}
void dispatch_async_f(struct dispatch_queue_s*q,void*ctx,void(*cb)(void*)){
 if(q!=&_dispatch_main_q||ctx||async_cb) failed=5;
 async_cb=cb;
}
static void modelMove(id v,SEL s){if(v!=&obj || s!=&move)failed=6;calls++;}
static id modelWindow(id v,SEL s){if(v!=&obj || s!=&win)failed=7;return attached ? v:0;}
static void modelHide(id v,SEL s,_Bool b){
 if (v!=&obj || s!=&hide || !attached)failed=8;
 if (++depth>2){failed=9;return;}
 hides++; active=b;
 if(b && mode==1) ((void(*)(id,SEL,_Bool))h.func)(v,s,0);
 if(b && mode==2) ((Action)callback)(v,&move);
 depth--;
}
void setup(int scenario){
 mode=scenario; mainThread=1;
 m.func=(IMP)modelMove; m.sig="v16@0:8";
 h.func=(IMP)modelHide; h.sig="v20@0:8B16";
 w.func=(IMP)modelWindow; w.sig="@16@0:8";
}
int check(void){
 if(!async_cb||callback) return 10;
 async_cb(0); if(!callback || failed) return failed?failed:11;
 for(int i=0;i<10000;i++){
   active=calls=hides=depth=0;
   attached=1; mainThread=mode!=3; ownSetter=mode==4;
   ((Action)callback)(&obj,&move);
   if (failed || depth || hides!=(mode==1?2:mode>=3?0:1) || calls!=(mode==2?2:1) || active!=(mode==0||mode==2))return failed?failed:12;
   attached=0;
   ((Action)callback)(&obj,&move);
   if (calls!=(mode==2?3:2) || failed) return failed?failed:13;
 }
 return failed;
}
