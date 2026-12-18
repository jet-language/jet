/* Real Jet object client:; no provider implementations.
 * CAbiHost carrier layouts; frozen seed 89622-89747 (record_index_stop),
 * 72109-72218 (renders); current Host adds AlreadyExists/Unsupported. */
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <inttypes.h>
#include "JetStringValue.h"
typedef struct { unsigned char *data; int64_t len,capacity,cache; } Text;
// An optional text field: a presence word, then the String value it owns.
typedef struct { int64_t present; JetString text; } OptText;
typedef struct { int64_t operation; OptText resource; int64_t present,code; OptText cause; } Context;
typedef struct { int64_t kind,operation; OptText resource; int64_t present,code; OptText cause; int64_t limit; } Error;
_Static_assert(sizeof(Context)==88 && _Alignof(Context)==8 && offsetof(Context,present)==40 && offsetof(Context,cause)==56,"context ABI");
_Static_assert(sizeof(Error)==104 && _Alignof(Error)==8 && offsetof(Error,resource)==16 && offsetof(Error,limit)==96,"error ABI");
_Static_assert(sizeof(Text)==32 && _Alignof(Text)==8,"heap text header");
extern void jet_rt_alloc_init(void);
extern void *jet_rt_alloc(int64_t,int64_t);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Text *jet_rt_string_from_static(const char *,int64_t);
extern void jet_rt_string_drop(Text *);
extern int64_t jet_int_owned_from_i64(int64_t);
extern int64_t jet_int_add(int64_t,int64_t);
extern int64_t jet_int_owned_to_i64(int64_t);
extern void jet_rt_int_drop(int64_t);
extern Context *jet_rt_record_new_io_context(int64_t,JetString **,int64_t *,JetString **);
extern Context *jet_rt_handle_clone_io_context(Context *);
extern void jet_rt_handle_drop_io_context(Context *);
extern bool jet_rt_handle_eq_io_context(Context *,Context *);
JET_STRING_INTO(jet_rt_handle_debug_io_context,Context *)
extern int64_t jet_rt_record_get_io_context_operation(Context *);
extern int64_t jet_rt_record_get_io_context_resource_into(JetString *,Context *);
extern int64_t jet_rt_record_get_io_context_cause_into(JetString *,Context *);
extern int64_t jet_rt_record_get_io_context_os_code(Context *,int64_t *);
extern Error *jet_rt_handle_clone_io_error(Error *);
extern void jet_rt_handle_drop_io_error(Error *);
extern bool jet_rt_handle_eq_io_error(Error *,Error *);
JET_STRING_INTO(jet_rt_handle_debug_io_error,Error *)
JET_STRING_INTO(jet_rt_handle_show_io_error,Error *)
JET_STRING_INTO(jet_rt_handle_display_io_error,Error *)
extern int64_t jet_rt_record_tag_io_error(Error *);
extern Error *jet_rt_record_new_io_error_resource_limit(int64_t);
extern int64_t jet_rt_record_get_io_error_resource_limit(Error *);
extern int64_t *jet_rt_handle_clone_io_operation(int64_t *);
extern void jet_rt_handle_drop_io_operation(int64_t *);
extern bool jet_rt_handle_eq_io_operation(int64_t *,int64_t *);
#define VARIANT(name) extern Error *jet_rt_record_new_io_error_##name(Context *); extern Context *jet_rt_record_get_io_error_##name(Error *)
VARIANT(invalid_input); VARIANT(not_found); VARIANT(permission_denied); VARIANT(timed_out);
VARIANT(canceled); VARIANT(closed); VARIANT(protocol); VARIANT(other);
VARIANT(already_exists); VARIANT(unsupported);
#undef VARIANT
typedef Error *(*Ctor)(Context *);
typedef Context *(*Get)(Error *);
static const Ctor ctors[]={jet_rt_record_new_io_error_invalid_input,jet_rt_record_new_io_error_not_found,jet_rt_record_new_io_error_permission_denied,jet_rt_record_new_io_error_timed_out,jet_rt_record_new_io_error_canceled,jet_rt_record_new_io_error_closed,jet_rt_record_new_io_error_protocol,jet_rt_record_new_io_error_other,jet_rt_record_new_io_error_already_exists,jet_rt_record_new_io_error_unsupported};
static const Get getters[]={jet_rt_record_get_io_error_invalid_input,jet_rt_record_get_io_error_not_found,jet_rt_record_get_io_error_permission_denied,jet_rt_record_get_io_error_timed_out,jet_rt_record_get_io_error_canceled,jet_rt_record_get_io_error_closed,jet_rt_record_get_io_error_protocol,jet_rt_record_get_io_error_other,jet_rt_record_get_io_error_already_exists,jet_rt_record_get_io_error_unsupported};
static const char *const variants[]={"InvalidInput","NotFound","PermissionDenied","TimedOut","Canceled","Closed","Protocol","Other","AlreadyExists","Unsupported"};
static const char *const kinds[]={"invalid input","not found","permission denied","timed out","canceled","closed","protocol error","I/O error","I/O error","I/O error"};
static const char *const operations[]={"Read","Write","Flush","Connect","Accept","Close","Resolve","Codec"};
static const char *const lower_ops[]={"read","write","flush","connect","accept","close","resolve","codec"};
struct Watch { void *ptr; int64_t size,align; unsigned freed; };
static struct Watch watched[32768];
static size_t count,intercepted;
// Every carrier owns its own text, so no live block is watched twice; an
// address the heap reuses after a free is a new entry.
static void watch(void *ptr,int64_t size,int64_t align) {
    assert(ptr && count<sizeof(watched)/sizeof(watched[0]));
    for(size_t i=0;i<count;++i) assert(watched[i].ptr!=ptr || watched[i].freed);
    watched[count++]=(struct Watch){ptr,size,align,0};
}
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *ptr,int64_t size,int64_t align) {
    ++intercepted;
    for(size_t i=count;i>0;--i) if(watched[i-1].ptr==ptr && !watched[i-1].freed) {
        assert(watched[i-1].size==size && watched[i-1].align==align);
        watched[i-1].freed=1; break;
    }
}
static void text_watch(Text *text) { if(text) jet_text_watch_blocks(text,watch); }
static void field_watch(const OptText *field) { if(field->present) jet_string_watch_blocks(&field->text,watch); }
static void context_watch(Context *c) { watch(c,88,8); field_watch(&c->resource); field_watch(&c->cause); }
static void error_watch(Error *e,bool children) { watch(e,104,8); if(children) { field_watch(&e->resource); field_watch(&e->cause); } }
// A rendering is a String value the caller owns: each block it holds is freed once.
static void expect(JetString got,const char *wanted) {
    assert(jet_string_len(&got)==(int64_t)strlen(wanted));
    assert(!memcmp(jet_string_data(&got),wanted,strlen(wanted)));
    jet_string_watch_blocks(&got,watch); jet_rt_string_drop((Text *)(void *)&got);
}
static void text_is(const OptText *field,const char *wanted) {
    assert(field->present==1 && jet_string_len(&field->text)==(int64_t)strlen(wanted));
    assert(!memcmp(jet_string_data(&field->text),wanted,strlen(wanted)));
}
// Swaps in an inline copy whose first byte differs, probes equality, restores.
static void probe_text(Context *a,Context *b,JetString *slot) {
    JetString kept=*slot; unsigned char bytes[8]; int64_t len=jet_string_len(&kept); assert(len<=8);
    memcpy(bytes,jet_string_data(&kept),(size_t)len); bytes[0]^=1;
    *slot=jet_string_borrow(bytes,len,0);
    assert(!jet_rt_handle_eq_io_context(a,b));
    *slot=kept;
}
static void context_eq_fields(Context *a,Context *b) {
    assert(jet_rt_handle_eq_io_context(a,b));
    b->operation^=1; assert(!jet_rt_handle_eq_io_context(a,b)); b->operation^=1;
    b->present=0; assert(!jet_rt_handle_eq_io_context(a,b)); b->present=0x100;
    b->code^=1; assert(!jet_rt_handle_eq_io_context(a,b)); b->code^=1;
    b->resource.present=0; assert(!jet_rt_handle_eq_io_context(a,b)); b->resource.present=1;
    b->cause.present=0; assert(!jet_rt_handle_eq_io_context(a,b)); b->cause.present=1;
    if(jet_string_len(&b->resource.text)) probe_text(a,b,&b->resource.text);
    if(jet_string_len(&b->cause.text)) probe_text(a,b,&b->cause.text);
    a->present=0; b->present=0; b->code^=1; assert(jet_rt_handle_eq_io_context(a,b)); b->code^=1;
    a->present=1; b->present=0x100; assert(jet_rt_handle_eq_io_context(a,b));
}
static void stop_mode(const char *mode) {
    if(!strcmp(mode,"bad-op-low")) { (void)jet_rt_record_new_io_context(-1,NULL,NULL,NULL); return; }
    if(!strcmp(mode,"bad-op-high")) { (void)jet_rt_record_new_io_context(8,NULL,NULL,NULL); return; }
    if(!strcmp(mode,"bad-limit-low")) { (void)jet_rt_record_new_io_error_resource_limit(-1); return; }
    if(!strcmp(mode,"bad-limit-high")) { (void)jet_rt_record_new_io_error_resource_limit(5); return; }
    if(!strcmp(mode,"code-overflow") || !strcmp(mode,"code-underflow")) {
        bool negative=!strcmp(mode,"code-underflow");
        int64_t bound=jet_int_owned_from_i64(negative ? INT64_MIN : INT64_MAX);
        int64_t one=jet_int_owned_from_i64(negative ? -1 : 1);
        int64_t outside=jet_int_add(bound,one);
        (void)jet_rt_record_new_io_context(0,NULL,&outside,NULL); return;
    }
    Context *c=jet_rt_record_new_io_context(0,NULL,NULL,NULL);
    Error *e=jet_rt_record_new_io_error_other(c);
    if(!strcmp(mode,"wrong-limit")) { (void)jet_rt_record_get_io_error_resource_limit(e); return; }
    if(!strcmp(mode,"wrong-context")) { (void)jet_rt_record_get_io_error_not_found(e); return; }
    if(!strcmp(mode,"limit-as-context")) { (void)jet_rt_record_get_io_error_other(jet_rt_record_new_io_error_resource_limit(0)); return; }
    assert(!"unknown mode");
}
int main(int argc,char **argv) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    if(argc==2) { stop_mode(argv[1]); return 99; }
    jet_rt_handle_drop_io_context(NULL); jet_rt_handle_drop_io_error(NULL); jet_rt_handle_drop_io_operation(NULL);
    for(int64_t op=0;op<8;++op) {
        int64_t *handle=jet_rt_alloc(8,8); *handle=op; watch(handle,8,8);
        int64_t *copy=jet_rt_handle_clone_io_operation(handle); watch(copy,8,8);
        assert(copy!=handle && *copy==op && jet_rt_handle_eq_io_operation(handle,copy));
        *copy=(op+1)%8; assert(!jet_rt_handle_eq_io_operation(handle,copy));
        jet_rt_handle_drop_io_operation(copy); jet_rt_handle_drop_io_operation(handle);
    }
    const int64_t codes[]={INT64_MIN,-1,0,INT64_MAX};
    const char *const texts[]={"","r"};
    for(int64_t op=0;op<8;++op) for(size_t v=0;v<10;++v) for(unsigned mask=0;mask<8;++mask) for(size_t ci=0;ci<4;++ci) for(size_t ti=0;ti<2;++ti) {
        Text *resource=jet_rt_string_from_static(texts[ti],(int64_t)strlen(texts[ti]));
        Text *cause=jet_rt_string_from_static(texts[ti],(int64_t)strlen(texts[ti]));
        text_watch(resource); text_watch(cause);
        // Each option box holds the address of a borrowed String value.
        JetString resource_value=jet_string_of_handle(resource),cause_value=jet_string_of_handle(cause);
        JetString *resource_box=&resource_value,*cause_box=&cause_value;
        int64_t code=jet_int_owned_from_i64(codes[ci]);
        Context *c=jet_rt_record_new_io_context(op,mask&1 ? &resource_box : NULL,mask&2 ? &code : NULL,mask&4 ? &cause_box : NULL);
        context_watch(c);
        assert(jet_rt_record_get_io_context_operation(c)==op);
        if(mask&1) text_is(&c->resource,texts[ti]); else assert(!c->resource.present);
        if(mask&4) text_is(&c->cause,texts[ti]); else assert(!c->cause.present);
        // These texts are short, so the context holds inline copies and no
        // owner of the caller's texts.
        if(mask&1) assert(jet_string_is_inline(&c->resource.text));
        if(mask&4) assert(jet_string_is_inline(&c->cause.text));
        JetString out; int64_t out_code=0;
        assert(jet_rt_record_get_io_context_resource_into(&out,c)==(int64_t)(mask&1));
        if(mask&1) { assert(jet_string_is_inline(&out)); expect(out,texts[ti]); }
        assert(jet_rt_record_get_io_context_cause_into(&out,c)==(int64_t)((mask>>2)&1));
        if(mask&4) { assert(jet_string_is_inline(&out)); expect(out,texts[ti]); }
        assert(jet_rt_record_get_io_context_os_code(c,&out_code)==(int64_t)((mask>>1)&1));
        if(mask&2) { assert(jet_int_owned_to_i64(out_code)==codes[ci]); jet_rt_int_drop(out_code); c->present=0x100; }
        Context *cc=jet_rt_handle_clone_io_context(c); context_watch(cc);
        assert(jet_rt_handle_eq_io_context(c,cc));
        if(mask==7) context_eq_fields(c,cc);
        else if(!(mask&2)) { cc->code=INT64_MIN; assert(jet_rt_handle_eq_io_context(c,cc)); }
        char r[64],o[64],a[64],ctx[512],debug[640],show[256];
        snprintf(r,sizeof(r),mask&1 ? "Val(\"%s\")" : "None",texts[ti]);
        snprintf(a,sizeof(a),mask&4 ? "Val(\"%s\")" : "None",texts[ti]);
        if(mask&2) snprintf(o,sizeof(o),"Val(%" PRId64 ")",codes[ci]); else strcpy(o,"None");
        snprintf(ctx,sizeof(ctx),"IOContext { operation: %s, resource: %s, os_code: %s, cause: %s }",operations[op],r,o,a);
        expect(jet_rt_handle_debug_io_context(c),ctx);
        OptText moved_resource=c->resource,moved_cause=c->cause;
        Error *e=ctors[v](c); error_watch(e,false);
        assert(!memcmp(&e->resource,&moved_resource,sizeof(OptText)) && !memcmp(&e->cause,&moved_cause,sizeof(OptText)));
        assert(jet_rt_record_tag_io_error(e)==(int64_t)(v<8 ? v : v+1));
        Context *got=getters[v](e); context_watch(got); assert(jet_rt_handle_eq_io_context(cc,got));
        Error *ec=jet_rt_handle_clone_io_error(e); error_watch(ec,true);
        assert(jet_rt_handle_eq_io_error(e,ec)); ec->kind^=1; assert(!jet_rt_handle_eq_io_error(e,ec)); ec->kind^=1;
        ec->operation^=1; assert(!jet_rt_handle_eq_io_error(e,ec)); ec->operation^=1;
        if(mask&2) { ec->present=1; assert(jet_rt_handle_eq_io_error(e,ec)); ec->code^=1; assert(!jet_rt_handle_eq_io_error(e,ec)); ec->code^=1; }
        else { ec->code=INT64_MAX; assert(jet_rt_handle_eq_io_error(e,ec)); }
        snprintf(debug,sizeof(debug),"%s(%s)",variants[v],ctx); expect(jet_rt_handle_debug_io_error(e),debug);
        snprintf(show,sizeof(show),"%s during %s%s%s%s%s%s",kinds[v],lower_ops[op],mask&1 ? " `" : "",mask&1 ? texts[ti] : "",mask&1 ? "`" : "",mask&4 ? ": " : "",mask&4 ? texts[ti] : "");
        expect(jet_rt_handle_show_io_error(e),show); expect(jet_rt_handle_display_io_error(e),show);
        jet_rt_handle_drop_io_error(e); expect(jet_rt_handle_debug_io_context(got),ctx);
        jet_rt_handle_drop_io_context(got); jet_rt_handle_drop_io_context(cc); jet_rt_handle_drop_io_error(ec);
        jet_rt_string_drop(resource); jet_rt_string_drop(cause); jet_rt_int_drop(code);
        /* Watched addresses may be reused only after all owners in this cell die. */
        for(size_t i=0;i<count;++i) assert(watched[i].freed==1);
        count=0;
    }
    const char *const limits[]={"WallTime","CPUTime","Memory","OpenFiles","Output"};
    const char *const limit_show[]={"wall time","CPU time","memory","open file handles","output"};
    for(int64_t i=0;i<5;++i) {
        Error *e=jet_rt_record_new_io_error_resource_limit(i); error_watch(e,true);
        Error *copy=jet_rt_handle_clone_io_error(e); error_watch(copy,true);
        assert(jet_rt_record_tag_io_error(e)==8 && jet_rt_record_get_io_error_resource_limit(e)==i);
        assert(jet_rt_handle_eq_io_error(e,copy)); copy->operation=7; copy->present=0x100; copy->code=INT64_MAX;
        assert(jet_rt_handle_eq_io_error(e,copy)); copy->limit=(i+1)%5; assert(!jet_rt_handle_eq_io_error(e,copy));
        char debug[80],show[120]; snprintf(debug,sizeof(debug),"ResourceLimit(%s)",limits[i]);
        snprintf(show,sizeof(show),"process resource limit exceeded: %s",limit_show[i]);
        expect(jet_rt_handle_debug_io_error(e),debug); expect(jet_rt_handle_show_io_error(e),show); expect(jet_rt_handle_display_io_error(e),show);
        jet_rt_handle_drop_io_error(e); jet_rt_handle_drop_io_error(copy);
    }
    static const char raw[]="a\0\n\r\t\\\"'\x7f\xc2\x85\xcc\x81\xe2\x80\x8d\xf0\x9f\x98\x80";
    Text *quoted=jet_rt_string_from_static(raw,sizeof(raw)-1); text_watch(quoted);
    JetString quoted_value=jet_string_of_handle(quoted),*quoted_box=&quoted_value;
    Context *q=jet_rt_record_new_io_context(7,&quoted_box,NULL,&quoted_box); context_watch(q);
    expect(jet_rt_handle_debug_io_context(q),"IOContext { operation: Codec, resource: Val(\"a\\0\\n\\r\\t\\\\\\\"'\\u{7f}\\u{85}\\u{301}\\u{200d}\xf0\x9f\x98\x80\"), os_code: None, cause: Val(\"a\\0\\n\\r\\t\\\\\\\"'\\u{7f}\\u{85}\\u{301}\\u{200d}\xf0\x9f\x98\x80\") }");
    jet_rt_handle_drop_io_context(q); jet_rt_string_drop(quoted);
    // A long text is copied: each present field owns a heap text of its own,
    // through every clone; a move keeps the moved context's.
    static const char long_text[]="an IOContext resource past the inline cap";
    Text *held=jet_rt_string_from_static(long_text,sizeof(long_text)-1); text_watch(held);
    JetString held_value=jet_string_of_handle(held),*held_box=&held_value;
    Context *l=jet_rt_record_new_io_context(0,&held_box,NULL,&held_box); context_watch(l);
    assert(jet_string_is_owned(&l->resource.text) && jet_string_is_owned(&l->cause.text));
    assert(jet_string_owner(&l->resource.text)!=(uint64_t)(uintptr_t)held && jet_string_owner(&l->cause.text)!=(uint64_t)(uintptr_t)held);
    Context *lc=jet_rt_handle_clone_io_context(l); context_watch(lc);
    OptText moved_resource=lc->resource,moved_cause=lc->cause;
    Error *le=jet_rt_record_new_io_error_other(lc); error_watch(le,false);
    assert(!memcmp(&le->resource,&moved_resource,sizeof(OptText)) && !memcmp(&le->cause,&moved_cause,sizeof(OptText)));
    jet_rt_handle_drop_io_error(le); jet_rt_handle_drop_io_context(l);
    jet_rt_string_drop(held);
    assert(intercepted>0); for(size_t i=0;i<count;++i) assert(watched[i].freed==1);
    puts("IO37: operations=8 variants=11 limits=5 ownership/eq/render/options/word-presence OK");
    return 0;
}
