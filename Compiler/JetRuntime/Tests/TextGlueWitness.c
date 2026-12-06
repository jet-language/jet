// Real Jet-object client. No runtime substitutes.
// Native TextGlueABI layout. Goldens: a single message copied verbatim by every
// render, as a String value: inline when short, else an owner of the message.
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
typedef struct { unsigned char *data; int64_t length,capacity,cache; } Text;
typedef struct { JetString message; } Message;
typedef struct { JetString path,reason; } Field;
_Static_assert(sizeof(Message)==24 && sizeof(Field)==48,"error layouts");
extern void jet_rt_alloc_init(void);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Text *jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_drop(void *);
#define MESSAGE_API(name,field) \
extern Message *jet_rt_record_new_##name(JetString *); \
extern Message *jet_rt_handle_clone_##name(Message *); \
extern void jet_rt_handle_drop_##name(Message *); \
extern bool jet_rt_handle_eq_##name(Message *,Message *); \
JET_STRING_INTO(jet_rt_record_get_##name##_##field,Message *) \
JET_STRING_INTO(jet_rt_handle_show_##name,Message *) \
JET_STRING_INTO(jet_rt_handle_display_##name,Message *) \
JET_STRING_INTO(jet_rt_handle_debug_##name,Message *)
MESSAGE_API(text_error,message); MESSAGE_API(utf8_error,message); MESSAGE_API(range_error,reason);
extern Field *jet_rt_record_new_field_error(JetString *,JetString *);
extern Field *jet_rt_handle_clone_field_error(Field *);
extern void jet_rt_handle_drop_field_error(Field *);
extern bool jet_rt_handle_eq_field_error(Field *,Field *);
JET_STRING_INTO(jet_rt_record_get_field_error_path,Field *)
JET_STRING_INTO(jet_rt_record_get_field_error_reason,Field *)
JET_STRING_INTO(jet_rt_handle_show_field_error,Field *)
JET_STRING_INTO(jet_rt_handle_display_field_error,Field *)
JET_STRING_INTO(jet_rt_handle_debug_field_error,Field *)
static struct { void *pointer; int64_t bytes,align; unsigned frees; } watched[40];
static size_t count;
static unsigned intercepted;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *p,int64_t bytes,int64_t align) {
    ++intercepted;
    for(size_t i=0;i<count;++i) if(watched[i].pointer==p) {
        assert(bytes==watched[i].bytes && align==watched[i].align); assert(++watched[i].frees==1);
    }
}
// Texts are shared by refcount, so carriers, clones, getters and renders can
// name one text block: it is watched once and must be freed exactly once.
static void watch(void *p,int64_t bytes,int64_t align) {
    assert(p); for(size_t i=0;i<count;++i) if(watched[i].pointer==p) { assert(watched[i].bytes==bytes && watched[i].align==align); return; }
    assert(count<40); watched[count].pointer=p; watched[count].bytes=bytes; watched[count].align=align; watched[count++].frees=0;
}
static unsigned frees_of(void *p) { for(size_t i=0;i<count;++i) if(watched[i].pointer==p) return watched[i].frees; assert(!"not watched"); return 0; }
static int64_t owners(Text *t) { return *(int64_t *)((char *)t-8) & 0x3fffffffffffffff; }
static void watch_text(Text *t) { jet_text_watch_blocks(t,watch); }
static void done(void) { assert(intercepted>0); for(size_t i=0;i<count;++i) assert(watched[i].frees==1); count=0; }
static Text *text(const char *s) { return jet_rt_string_from_static(s,(int64_t)strlen(s)); }
static void value_is(const JetString *v,const char *s) { assert(jet_string_len(v)==(int64_t)strlen(s)); assert(memcmp(jet_string_data(v),s,strlen(s))==0); }
// Whether value `v` is owned by text `t`: one more owner of its bytes.
static bool owned_by(const JetString *v,Text *t) { return jet_string_is_owned(v) && jet_string_owner(v)==(uint64_t)(uintptr_t)t && jet_string_data(v)==t->data; }
// A static value of `v`'s bytes with the first byte changed, for inequality
// probes on shared texts; its bytes live in `buffer`.
static JetString flipped(const JetString *v,unsigned char buffer[32]) {
    int64_t length=jet_string_len(v); assert(length>0 && length<=32);
    memcpy(buffer,jet_string_data(v),(size_t)length); buffer[0]^=1;
    return jet_string_borrow(buffer,length,NULL);
}
typedef struct {
    Message *(*new_value)(JetString *), *(*clone)(Message *);
    void (*drop)(Message *); bool (*eq)(Message *,Message *);
    JetString (*get)(Message *), (*show)(Message *), (*display)(Message *), (*debug)(Message *);
} MessageAPI;
#define API(name,field) {jet_rt_record_new_##name,jet_rt_handle_clone_##name,jet_rt_handle_drop_##name,jet_rt_handle_eq_##name,jet_rt_record_get_##name##_##field,jet_rt_handle_show_##name,jet_rt_handle_display_##name,jet_rt_handle_debug_##name}
static void messages(MessageAPI api) {
    const char *goldens[]={"","plain","\xcf\x80\n`quoted`","a message long enough to share"};
    for(size_t i=0;i<4;++i) {
        // A record holds a clone of the message value: a short message
        // inline, a long one as one more owner of its text.
        bool shared=strlen(goldens[i])>JET_STRING_INLINE_MAX;
        Text *input=text(goldens[i]); JetString given=jet_string_of_handle(input);
        Message *a=api.new_value(&given), *b=api.clone(a);
        assert(a!=b && api.eq(a,b) && api.eq(a,a));
        if(shared) assert(owned_by(&a->message,input) && owned_by(&b->message,input) && owners(input)==3);
        else assert(jet_string_is_inline(&a->message) && jet_string_is_inline(&b->message) && owners(input)==1);
        jet_rt_string_drop(input);
        JetString g=api.get(a), s=api.show(a), d=api.display(a), dbg=api.debug(a);
        // A short message reads and renders inline; a long one reads and
        // renders as one more owner of it.
        if(shared) assert(owned_by(&g,input) && owned_by(&s,input) && owned_by(&d,input) && owned_by(&dbg,input) && owners(input)==6);
        else assert(jet_string_is_inline(&g) && jet_string_is_inline(&s) && jet_string_is_inline(&d) && jet_string_is_inline(&dbg));
        value_is(&a->message,goldens[i]); value_is(&g,goldens[i]); value_is(&s,goldens[i]); value_is(&d,goldens[i]); value_is(&dbg,goldens[i]);
        JetString saved=b->message; unsigned char buffer[32];
        if(jet_string_len(&saved)) { b->message=flipped(&saved,buffer); assert(!api.eq(a,b)); b->message=saved; }
        b->message=jet_string_static("other"); assert(!api.eq(a,b)); b->message=saved;
        watch(a,sizeof(Message),8); watch(b,sizeof(Message),8);
        if(shared) watch_text(input);
        api.drop(a); api.drop(b); assert(frees_of(a)==1 && frees_of(b)==1);
        // The last owner frees the message once: a long getter value and its
        // renders outlive the record.
        if(shared) { assert(owners(input)==4 && frees_of((char *)input-8)==0); jet_rt_string_drop(&g); jet_rt_string_drop(&s); jet_rt_string_drop(&d); assert(owners(input)==1 && frees_of((char *)input-8)==0); value_is(&dbg,goldens[i]); jet_rt_string_drop(&dbg); }
        else { value_is(&g,goldens[i]); jet_rt_string_drop(&g); jet_rt_string_drop(&s); jet_rt_string_drop(&d); jet_rt_string_drop(&dbg); }
        done();
    }
    api.drop(NULL);
}
static void fields(void) {
    const char *paths[]={"","x.y","items[0]","\xcf\x80`\n","a.long.path.that.needs.a.heap"};
    const char *goldens[]={"bad","at `x.y`: bad","at `items[0]`: bad","at `\xcf\x80`\n`: bad","at `a.long.path.that.needs.a.heap`: bad"};
    for(size_t i=0;i<5;++i) {
        // A short field is held inline; a long one as one more owner of it.
        bool held=strlen(paths[i])>JET_STRING_INLINE_MAX;
        Text *p=text(paths[i]), *r=text("bad"); JetString path=jet_string_of_handle(p), reason=jet_string_of_handle(r);
        Field *a=jet_rt_record_new_field_error(&path,&reason), *b=jet_rt_handle_clone_field_error(a);
        assert(a!=b && jet_string_is_inline(&a->reason) && jet_string_is_inline(&b->reason) && owners(r)==1);
        if(held) assert(owned_by(&a->path,p) && owned_by(&b->path,p) && owners(p)==3);
        else assert(jet_string_is_inline(&a->path) && jet_string_is_inline(&b->path) && owners(p)==1);
        jet_rt_string_drop(p); jet_rt_string_drop(r); assert(jet_rt_handle_eq_field_error(a,b));
        JetString gp=jet_rt_record_get_field_error_path(a), gr=jet_rt_record_get_field_error_reason(a);
        if(held) assert(owned_by(&gp,p) && owners(p)==3); else assert(jet_string_is_inline(&gp));
        assert(jet_string_is_inline(&gr));
        JetString s=jet_rt_handle_show_field_error(a), d=jet_rt_handle_display_field_error(a), dbg=jet_rt_handle_debug_field_error(a);
        // An empty path renders the reason; any other path builds a new text. A
        // short render is inline; a long one owns its own block.
        if(strlen(goldens[i])<=JET_STRING_INLINE_MAX) assert(jet_string_is_inline(&s) && jet_string_is_inline(&d) && jet_string_is_inline(&dbg));
        else assert(jet_string_is_owned(&s) && jet_string_is_owned(&d) && jet_string_is_owned(&dbg) && jet_string_owner(&s)!=jet_string_owner(&d) && jet_string_owner(&s)!=jet_string_owner(&dbg) && jet_string_owner(&d)!=jet_string_owner(&dbg) && jet_string_owner(&s)!=(uint64_t)(uintptr_t)p);
        if(held) assert(owners(p)==3);
        value_is(&s,goldens[i]); value_is(&d,goldens[i]); value_is(&dbg,goldens[i]);
        JetString old=b->path; b->path=jet_string_static("changed"); assert(!jet_rt_handle_eq_field_error(a,b)); b->path=old;
        unsigned char buffer[32]; old=b->reason; b->reason=flipped(&old,buffer); assert(!jet_rt_handle_eq_field_error(a,b)); b->reason=old;
        watch(a,sizeof(Field),8); watch(b,sizeof(Field),8); jet_string_watch_blocks(&s,watch); jet_string_watch_blocks(&d,watch); jet_string_watch_blocks(&dbg,watch);
        if(held) watch_text(p);
        jet_rt_handle_drop_field_error(a); jet_rt_handle_drop_field_error(b);
        assert(frees_of(a)==1 && frees_of(b)==1);
        if(held) assert(owners(p)==1 && frees_of((char *)p-8)==0);
        value_is(&gp,paths[i]); value_is(&gr,"bad");
        jet_rt_string_drop(&gp); jet_rt_string_drop(&gr); jet_rt_string_drop(&s); jet_rt_string_drop(&d); jet_rt_string_drop(&dbg); done();
    }
    jet_rt_handle_drop_field_error(NULL);
}
int main(void) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    MessageAPI apis[]={API(text_error,message),API(utf8_error,message),API(range_error,reason)};
    for(size_t i=0;i<3;++i) messages(apis[i]);
    fields(); puts("TextGlue ownership/equality/render OK"); return 0;
}
