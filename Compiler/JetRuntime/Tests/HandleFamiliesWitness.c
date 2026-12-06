// Real Jet runtime only.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
typedef struct { unsigned char *data; int64_t length,capacity,cache; } Text;
typedef struct { int64_t kind; JetString reason; } Failure;
_Static_assert(sizeof(Failure)==32 && offsetof(Failure,reason)==8,"CoreEnumABI TASK_FAILURE");
extern void jet_rt_alloc_init(void);
extern void *jet_rt_alloc(int64_t,int64_t);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Text *jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_drop(Text *);
extern void jet_rt_string_from_static_into(JetString *,const void *,int64_t);
#define UNIT_DECL(T) \
extern int64_t *jet_rt_handle_clone_##T(int64_t *); \
extern void jet_rt_handle_drop_##T(int64_t *); \
extern bool jet_rt_handle_eq_##T(int64_t *,int64_t *); \
JET_STRING_INTO(jet_rt_handle_show_##T,int64_t *) \
JET_STRING_INTO(jet_rt_handle_debug_##T,int64_t *) \
JET_STRING_INTO(jet_rt_handle_display_##T,int64_t *)
UNIT_DECL(env_error)
UNIT_DECL(jet_task_status)
extern Failure *jet_rt_record_new_jet_task_failure_canceled(void);
extern Failure *jet_rt_record_new_jet_task_failure_deadline_blown(void);
extern Failure *jet_rt_record_new_jet_task_failure_panicked(JetString *);
extern int64_t jet_rt_record_tag_jet_task_failure(Failure *);
JET_STRING_INTO(jet_rt_record_get_jet_task_failure_panicked,Failure *)
extern Failure *jet_rt_handle_clone_jet_task_failure(Failure *);
extern void jet_rt_handle_drop_jet_task_failure(Failure *);
extern bool jet_rt_handle_eq_jet_task_failure(Failure *,Failure *);
JET_STRING_INTO(jet_rt_handle_show_jet_task_failure,Failure *)
JET_STRING_INTO(jet_rt_handle_debug_jet_task_failure,Failure *)
JET_STRING_INTO(jet_rt_handle_display_jet_task_failure,Failure *)
static struct { void *pointer; int64_t size,align; unsigned frees; } watched[32];
static size_t count;
static unsigned intercepted;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *p,int64_t size,int64_t align) {
    ++intercepted;
    for(size_t i=0;i<count;++i) if(watched[i].pointer==p) { assert(size==watched[i].size && align==watched[i].align);assert(++watched[i].frees==1); }
}
// Texts are shared by refcount, so a value and its clone can name one text
// block: it is watched once and must be freed exactly once.
static void watch(void *p,int64_t size,int64_t align) { for(size_t i=0;i<count;++i) if(watched[i].pointer==p) { assert(watched[i].size==size && watched[i].align==align);return; } assert(count<32);watched[count].pointer=p;watched[count].size=size;watched[count].align=align;watched[count++].frees=0; }
static void freed(unsigned before) { assert(intercepted>before);for(size_t i=0;i<count;++i) assert(watched[i].frees==1);count=0; }
static int64_t owners(const void *t) { return *(const int64_t *)((const char *)t-8) & 0x3fffffffffffffff; }
// Swaps in a value of the slot's bytes with the first one flipped, checks the
// two carriers then differ, and puts the shared value back.
static void probe(JetString *slot,bool (*differs)(void *,void *),void *a,void *b) {
    JetString shared=*slot;char bytes[64];int64_t n=jet_string_len(&shared);assert(n>0 && n<=64);
    memcpy(bytes,jet_string_data(&shared),(size_t)n);bytes[0]^=1;jet_rt_string_from_static_into(slot,bytes,n);
    assert(differs(a,b));jet_rt_string_drop((Text *)(void *)slot);*slot=shared;
}
static bool failure_differs(void *a,void *b) { return !jet_rt_handle_eq_jet_task_failure(a,b); }
// A rendering is a String value the caller owns.
static void expect_value(JetString v,const char *s,int64_t n) { assert(jet_string_len(&v)==n);assert(memcmp(jet_string_data(&v),s,(size_t)n)==0);jet_rt_string_drop((Text *)(void *)&v); }
static void expect(JetString v,const char *s) { expect_value(v,s,(int64_t)strlen(s)); }
static void unit_cases(const char *const *goldens,int64_t variants,int64_t *(*clone)(int64_t *),void (*drop)(int64_t *),bool (*eq)(int64_t *,int64_t *),JetString (*show)(int64_t *),JetString (*debug)(int64_t *),JetString (*display)(int64_t *)) {
    for(int64_t kind=0;kind<variants;++kind) {
        int64_t *a=jet_rt_alloc(8,8);*a=kind;int64_t *b=clone(a);assert(a!=b && *b==kind && eq(a,a) && eq(a,b));
        expect(show(a),goldens[kind]);expect(debug(a),goldens[kind]);expect(display(a),goldens[kind]);*b=(kind+1)%variants;assert(!eq(a,b));
        watch(a,8,8);watch(b,8,8);unsigned before=intercepted;drop(a);drop(b);freed(before);
    }
    drop(NULL);
}
static void failure_cases(void) {
    // The last round panics with a reason past the inline bytes.
    const char reason[]="\xcc\x81""panic \"x\"\n\0",raw[]="Panicked(\xcc\x81""panic \"x\"\n\0)",wide[]="a panic reason past the inline bytes";
    for(int64_t round=0;round<4;++round) {
        int64_t kind=round<3?round:2;
        const char *said=round==3?wide:reason;int64_t n=round==3?(int64_t)sizeof(wide)-1:(int64_t)sizeof(reason)-1;
        Text *input=jet_rt_string_from_static(said,n);
        Failure *a=kind==0?jet_rt_record_new_jet_task_failure_canceled():kind==1?jet_rt_record_new_jet_task_failure_deadline_blown():jet_rt_record_new_jet_task_failure_panicked(JET_STRING_ARG(input)),*b=jet_rt_handle_clone_jet_task_failure(a);
        assert(a!=b && jet_rt_record_tag_jet_task_failure(a)==kind && jet_rt_handle_eq_jet_task_failure(a,a) && jet_rt_handle_eq_jet_task_failure(a,b));
        JetString getter={0,0,0};
        if(kind==2) {
            // A short reason is inline in each carrier and the getter's value;
            // a long one is one more owner of the caller's text in each.
            bool shared=n>JET_STRING_INLINE_MAX;
            assert(jet_string_len(&a->reason)==n && memcmp(jet_string_data(&a->reason),said,(size_t)n)==0 && jet_rt_handle_eq_jet_task_failure(a,b));
            if(shared) assert(jet_string_owner(&a->reason)==(uintptr_t)input && jet_string_owner(&b->reason)==(uintptr_t)input && owners(input)==3);
            else assert(jet_string_is_inline(&a->reason) && !memcmp(&a->reason,&b->reason,sizeof(JetString)) && owners(input)==1);
            getter=jet_rt_record_get_jet_task_failure_panicked(a);assert(shared?jet_string_owner(&getter)==(uintptr_t)input && owners(input)==4:jet_string_is_inline(&getter));
            if(shared) { expect(jet_rt_handle_show_jet_task_failure(a),"Panicked(a panic reason past the inline bytes)");expect(jet_rt_handle_debug_jet_task_failure(a),"Panicked(\"a panic reason past the inline bytes\")"); }
            else {
                expect_value(jet_rt_handle_show_jet_task_failure(a),raw,(int64_t)sizeof(raw)-1);expect_value(jet_rt_handle_display_jet_task_failure(a),raw,(int64_t)sizeof(raw)-1);
                expect(jet_rt_handle_debug_jet_task_failure(a),"Panicked(\"\\u{301}panic \\\"x\\\"\\n\\0\")");
            }
            probe(&b->reason,failure_differs,a,b);
        } else { const char *s=kind==0?"Canceled":"DeadlineBlown";expect(jet_rt_handle_show_jet_task_failure(a),s);expect(jet_rt_handle_debug_jet_task_failure(a),s);expect(jet_rt_handle_display_jet_task_failure(a),s); }
        jet_rt_string_drop(input);b->kind=(kind+1)%3;assert(!jet_rt_handle_eq_jet_task_failure(a,b));b->kind=kind;
        watch(a,32,8);watch(b,32,8);jet_string_watch_blocks(&a->reason,watch);jet_string_watch_blocks(&b->reason,watch);
        if(round==3) assert(owners(input)==3);
        unsigned before=intercepted;jet_rt_handle_drop_jet_task_failure(a);jet_rt_handle_drop_jet_task_failure(b);
        if(kind==2) expect_value(getter,said,n);
        freed(before);
    }
    jet_rt_handle_drop_jet_task_failure(NULL);
}
int main(int argc,char **argv) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    if(argc>1) { if(strcmp(argv[1],"wrong-failure-variant")==0) (void)jet_rt_record_get_jet_task_failure_panicked(jet_rt_record_new_jet_task_failure_canceled());else return 2;assert(!"stop returned"); }
    const char *env[]={"invalid environment variable name","invalid environment variable value","environment contains a name or value that is not valid Unicode"},*status[]={"Running","Paused","CancelRequested"};
    unit_cases(env,3,jet_rt_handle_clone_env_error,jet_rt_handle_drop_env_error,jet_rt_handle_eq_env_error,jet_rt_handle_show_env_error,jet_rt_handle_debug_env_error,jet_rt_handle_display_env_error);
    unit_cases(status,3,jet_rt_handle_clone_jet_task_status,jet_rt_handle_drop_jet_task_status,jet_rt_handle_eq_jet_task_status,jet_rt_handle_show_jet_task_status,jet_rt_handle_debug_jet_task_status,jet_rt_handle_display_jet_task_status);
    failure_cases();puts("handle-families witness OK");return 0;
}
