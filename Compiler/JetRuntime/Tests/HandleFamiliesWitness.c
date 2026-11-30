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
typedef struct { int64_t kind,limit; Text *operation; } WsError;
typedef struct { int64_t kind; union { JetString text; Bytes *bytes; int64_t code; } payload; JetString reason; } Message;
typedef struct { int64_t kind; Text *reason; } Failure;
_Static_assert(sizeof(WsError)==24 && offsetof(WsError,operation)==16,"WsABI error");
_Static_assert(sizeof(Message)==56 && offsetof(Message,reason)==32,"WsABI message");
_Static_assert(sizeof(Failure)==16 && offsetof(Failure,reason)==8,"CoreEnumABI TASK_FAILURE");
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
extern Failure *jet_rt_record_new_jet_task_failure_panicked(Text *);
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
static void watch_text(Text *t) { watch((char *)(t)-8,104,8);if((const char *)t->data!=(const char *)t+32) watch(t->data,t->capacity,1); }
static int64_t owners(Text *t) { return *(int64_t *)((char *)t-8) & 0x3fffffffffffffff; }
static Text *text(const char *s) { return jet_rt_string_from_static(s,(int64_t)strlen(s)); }
// An owned copy whose first byte differs, for inequality probes on shared texts.
static Text *flipped(Text *t) { char b[32];assert(t->length>0 && t->length<=32);memcpy(b,t->data,(size_t)t->length);b[0]^=1;Text *c=jet_rt_string_from_static(b,t->length);assert(c!=t && c->length==t->length && memcmp(c->data,b,(size_t)t->length)==0 && owners(c)==1);return c; }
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
    // Custom, not derive Debug: raw operation, signed limit.
    const char *goldens[]={"websocket URL is invalid","websocket handshake failed","websocket protocol error","websocket timed out","websocket is closed","websocket canceled","this build target lacks websocket client connect","websocket message exceeds -9223372036854775808 bytes","websocket I/O failed during read\"\n"};
    for(int64_t kind=0;kind<9;++kind) {
        WsError *a=jet_rt_alloc(24,8);a->kind=kind;a->limit=kind==7?INT64_MIN:0;a->operation=kind==8?text("read\"\n"):NULL;
        WsError *b=jet_rt_handle_clone_jet_ws_error(a);assert(a!=b && jet_rt_handle_eq_jet_ws_error(a,a) && jet_rt_handle_eq_jet_ws_error(a,b));
        if(kind==8) assert(a->operation==b->operation && owners(a->operation)==2);
        expect(jet_rt_handle_show_jet_ws_error(a),goldens[kind]);expect(jet_rt_handle_debug_jet_ws_error(a),goldens[kind]);expect(jet_rt_handle_display_jet_ws_error(a),goldens[kind]);
        b->kind=(kind+1)%9;assert(!jet_rt_handle_eq_jet_ws_error(a,b));b->kind=kind;
        if(kind==7) { b->limit=INT64_MAX;assert(!jet_rt_handle_eq_jet_ws_error(a,b));expect(jet_rt_handle_show_jet_ws_error(b),"websocket message exceeds 9223372036854775807 bytes"); }
        if(kind==8) { Text *shared=b->operation;b->operation=flipped(shared);assert(!jet_rt_handle_eq_jet_ws_error(a,b));jet_rt_string_drop(b->operation);b->operation=shared; }
        watch(a,24,8);watch(b,24,8);if(kind==8) { watch_text(a->operation);watch_text(b->operation); }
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
    const char reason[]="\xcc\x81""panic \"x\"\n\0",raw[]="Panicked(\xcc\x81""panic \"x\"\n\0)";
    for(int64_t kind=0;kind<3;++kind) {
        Text *input=jet_rt_string_from_static(reason,(int64_t)sizeof(reason)-1);
        Failure *a=kind==0?jet_rt_record_new_jet_task_failure_canceled():kind==1?jet_rt_record_new_jet_task_failure_deadline_blown():jet_rt_record_new_jet_task_failure_panicked(input),*b=jet_rt_handle_clone_jet_task_failure(a);
        assert(a!=b && jet_rt_record_tag_jet_task_failure(a)==kind && jet_rt_handle_eq_jet_task_failure(a,a) && jet_rt_handle_eq_jet_task_failure(a,b));
        JetString getter={0,0,0};
        if(kind==2) {
            // The reason is short: the getter's value is inline, no owner of the reason.
            assert(a->reason==input && b->reason==input && owners(input)==3);getter=jet_rt_record_get_jet_task_failure_panicked(a);assert(jet_string_is_inline(&getter) && owners(input)==3);
            expect_value(jet_rt_handle_show_jet_task_failure(a),raw,(int64_t)sizeof(raw)-1);expect_value(jet_rt_handle_display_jet_task_failure(a),raw,(int64_t)sizeof(raw)-1);
            expect(jet_rt_handle_debug_jet_task_failure(a),"Panicked(\"\\u{301}panic \\\"x\\\"\\n\\0\")");Text *shared=b->reason;b->reason=flipped(shared);assert(!jet_rt_handle_eq_jet_task_failure(a,b));jet_rt_string_drop(b->reason);b->reason=shared;
        } else { const char *s=kind==0?"Canceled":"DeadlineBlown";expect(jet_rt_handle_show_jet_task_failure(a),s);expect(jet_rt_handle_debug_jet_task_failure(a),s);expect(jet_rt_handle_display_jet_task_failure(a),s); }
        jet_rt_string_drop(input);b->kind=(kind+1)%3;assert(!jet_rt_handle_eq_jet_task_failure(a,b));b->kind=kind;
        watch(a,16,8);watch(b,16,8);if(kind==2) {watch_text(a->reason);watch_text(b->reason);assert(owners(a->reason)==2);}
        unsigned before=intercepted;jet_rt_handle_drop_jet_task_failure(a);jet_rt_handle_drop_jet_task_failure(b);
        if(kind==2) expect_value(getter,reason,(int64_t)sizeof(reason)-1);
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
