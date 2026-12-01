// Real Jet runtime only.
// WS_MESSAGE_U8_STRIDE must match composed RT_HOST_U8_STRIDE (canonical 1).
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
#ifndef WS_MESSAGE_U8_STRIDE
#define WS_MESSAGE_U8_STRIDE 1
#endif
_Static_assert(WS_MESSAGE_U8_STRIDE==1 || WS_MESSAGE_U8_STRIDE==8,"native U8 stride");
typedef struct { unsigned char *data; int64_t length,capacity,cache; } Text;
typedef struct { int64_t length,capacity; unsigned char *data; } Bytes;
typedef struct { int64_t kind,limit; JetString operation; } WsError;
typedef struct { int64_t kind; union { JetString text; Bytes *bytes; int64_t code; } payload; JetString reason; } Message;
typedef struct { int64_t kind; JetString reason; } Failure;
_Static_assert(sizeof(WsError)==40 && offsetof(WsError,operation)==16,"CoreEnumABI WS_ERROR");
_Static_assert(sizeof(Message)==56 && offsetof(Message,reason)==32,"WsABI message");
_Static_assert(sizeof(Failure)==32 && offsetof(Failure,reason)==8,"CoreEnumABI TASK_FAILURE");
extern void jet_rt_alloc_init(void);
extern void *jet_rt_alloc(int64_t,int64_t);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Text *jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_drop(Text *);
extern Bytes *jet_rt_bytes_unpack(const void *,int64_t);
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
extern WsError *jet_rt_handle_clone_jet_ws_error(WsError *);
extern void jet_rt_handle_drop_jet_ws_error(WsError *);
extern bool jet_rt_handle_eq_jet_ws_error(WsError *,WsError *);
JET_STRING_INTO(jet_rt_handle_show_jet_ws_error,WsError *)
JET_STRING_INTO(jet_rt_handle_debug_jet_ws_error,WsError *)
JET_STRING_INTO(jet_rt_handle_display_jet_ws_error,WsError *)
extern Message *jet_rt_handle_clone_jet_ws_message(Message *);
extern void jet_rt_handle_drop_jet_ws_message(Message *);
extern bool jet_rt_handle_eq_jet_ws_message(Message *,Message *);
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
static JetString value(const char *s) { JetString v;jet_rt_string_from_static_into(&v,s,(int64_t)strlen(s));return v; }
// A short text sits inline in its slot; a long one shares `owner`'s block.
static void held(const JetString *v,const char *s,const void *owner) {
    size_t n=strlen(s);assert(jet_string_len(v)==(int64_t)n && memcmp(jet_string_data(v),s,n)==0);
    if(n>JET_STRING_INLINE_MAX) assert(jet_string_owner(v)==(uint64_t)(uintptr_t)owner);else assert(jet_string_is_inline(v));
}
// Swaps in a value of the slot's bytes with the first one flipped, checks the
// two carriers then differ, and puts the shared value back.
static void probe(JetString *slot,bool (*differs)(void *,void *),void *a,void *b) {
    JetString shared=*slot;char bytes[64];int64_t n=jet_string_len(&shared);assert(n>0 && n<=64);
    memcpy(bytes,jet_string_data(&shared),(size_t)n);bytes[0]^=1;jet_rt_string_from_static_into(slot,bytes,n);
    assert(differs(a,b));jet_rt_string_drop((Text *)(void *)slot);*slot=shared;
}
static bool ws_error_differs(void *a,void *b) { return !jet_rt_handle_eq_jet_ws_error(a,b); }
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
static void ws_error_cases(void) {
    // Custom, not derive Debug: raw operation, signed limit. The last round is
    // an I/O failure whose operation is past the inline bytes.
    const char *goldens[]={"websocket URL is invalid","websocket handshake failed","websocket protocol error","websocket timed out","websocket is closed","websocket canceled","this build target lacks websocket client connect","websocket message exceeds -9223372036854775808 bytes","websocket I/O failed during read\"\n","websocket I/O failed during read\"\n from a peer that sent a long frame"};
    for(int64_t round=0;round<10;++round) {
        int64_t kind=round<9?round:8;
        const char *op=kind!=8?"":round==8?"read\"\n":"read\"\n from a peer that sent a long frame";
        WsError *a=jet_rt_alloc(40,8);a->kind=kind;a->limit=kind==7?INT64_MIN:0;a->operation=value(op);
        const void *owner=jet_string_is_owned(&a->operation)?(const void *)(uintptr_t)jet_string_owner(&a->operation):NULL;
        WsError *b=jet_rt_handle_clone_jet_ws_error(a);assert(a!=b && jet_rt_handle_eq_jet_ws_error(a,a) && jet_rt_handle_eq_jet_ws_error(a,b));
        held(&b->operation,op,owner);if(owner) assert(owners(owner)==2);
        expect(jet_rt_handle_show_jet_ws_error(a),goldens[round]);expect(jet_rt_handle_debug_jet_ws_error(a),goldens[round]);expect(jet_rt_handle_display_jet_ws_error(a),goldens[round]);
        b->kind=(kind+1)%9;assert(!jet_rt_handle_eq_jet_ws_error(a,b));b->kind=kind;
        if(kind==7) { b->limit=INT64_MAX;assert(!jet_rt_handle_eq_jet_ws_error(a,b));expect(jet_rt_handle_show_jet_ws_error(b),"websocket message exceeds 9223372036854775807 bytes"); }
        if(kind==8) probe(&b->operation,ws_error_differs,a,b);
        watch(a,40,8);watch(b,40,8);jet_string_watch_blocks(&a->operation,watch);jet_string_watch_blocks(&b->operation,watch);
        unsigned before=intercepted;jet_rt_handle_drop_jet_ws_error(a);jet_rt_handle_drop_jet_ws_error(b);freed(before);
    }
    jet_rt_handle_drop_jet_ws_error(NULL);
}
static void watch_message(Message *m) {
    watch(m,56,8);
    if(m->kind==0) jet_string_watch_blocks(&m->payload.text,watch);
    else if(m->kind==1) { Bytes *b=m->payload.bytes;watch(b,24,8);if(b->capacity) watch(b->data,b->capacity*WS_MESSAGE_U8_STRIDE,8); }
    else jet_string_watch_blocks(&m->reason,watch);
}
// Flipping the first byte of an inline value changes its text and nothing it owns.
static void flip_inline(JetString *v) { assert(jet_string_is_inline(v) && jet_string_len(v)>0);((unsigned char *)v)[0]^=1; }
static void ws_message_cases(void) {
    for(int64_t kind=0;kind<3;++kind) for(int empty=0;empty<2;++empty) {
        Message *a=jet_rt_alloc(56,8);memset(a,0,56);a->kind=kind;
        if(kind==0) { const char *s=empty?"":"text\"\n";jet_rt_string_from_static_into(&a->payload.text,s,(int64_t)strlen(s)); }
        else if(kind==1) { const unsigned char data[]={0,128,255};a->payload.bytes=jet_rt_bytes_unpack(data,empty?0:3); }
        else { const char *s=empty?"":"close reason";a->payload.code=INT64_MIN;jet_rt_string_from_static_into(&a->reason,s,(int64_t)strlen(s)); }
        Message *b=jet_rt_handle_clone_jet_ws_message(a);assert(a!=b && jet_rt_handle_eq_jet_ws_message(a,a) && jet_rt_handle_eq_jet_ws_message(a,b));
        // Short texts clone as inline copies of the same bytes.
        if(kind==0) { assert(jet_string_is_inline(&b->payload.text) && !memcmp(&a->payload.text,&b->payload.text,sizeof(JetString)));if(!empty) { flip_inline(&b->payload.text);assert(!jet_rt_handle_eq_jet_ws_message(a,b));flip_inline(&b->payload.text); } }
        else if(kind==1) {
            assert(a->payload.bytes!=b->payload.bytes);if(!empty) {
                assert(a->payload.bytes->data!=b->payload.bytes->data);
                for(int64_t i=0;i<3;++i) assert(a->payload.bytes->data[i*WS_MESSAGE_U8_STRIDE]==b->payload.bytes->data[i*WS_MESSAGE_U8_STRIDE]);
                b->payload.bytes->data[WS_MESSAGE_U8_STRIDE]=7;assert(!jet_rt_handle_eq_jet_ws_message(a,b));b->payload.bytes->data[WS_MESSAGE_U8_STRIDE]=128;
                b->payload.bytes->length=2;assert(!jet_rt_handle_eq_jet_ws_message(a,b));b->payload.bytes->length=3;
            }
        } else { assert(jet_string_is_inline(&b->reason) && !memcmp(&a->reason,&b->reason,sizeof(JetString)));b->payload.code=INT64_MAX;assert(!jet_rt_handle_eq_jet_ws_message(a,b));b->payload.code=INT64_MIN;if(!empty) { flip_inline(&b->reason);assert(!jet_rt_handle_eq_jet_ws_message(a,b));flip_inline(&b->reason); } }
        b->kind=(kind+1)%3;assert(!jet_rt_handle_eq_jet_ws_message(a,b));b->kind=kind;
        watch_message(a);watch_message(b);unsigned before=intercepted;jet_rt_handle_drop_jet_ws_message(a);jet_rt_handle_drop_jet_ws_message(b);freed(before);
    }
    jet_rt_handle_drop_jet_ws_message(NULL);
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
    ws_error_cases();ws_message_cases();failure_cases();puts("handle-families witness OK");return 0;
}
