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
typedef struct { JET_TEXT_SLOT(Text, message); } Message;
typedef struct { Text *path,*reason; } Field;
_Static_assert(sizeof(Message)==24 && sizeof(Field)==16,"error layouts");
extern void jet_rt_alloc_init(void);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Text *jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_drop(Text *);
#define MESSAGE_API(name,field) \
extern Message *jet_rt_record_new_##name(Text *); \
extern Message *jet_rt_handle_clone_##name(Message *); \
extern void jet_rt_handle_drop_##name(Message *); \
extern bool jet_rt_handle_eq_##name(Message *,Message *); \
JET_STRING_INTO(jet_rt_record_get_##name##_##field,Message *) \
JET_STRING_INTO(jet_rt_handle_show_##name,Message *) \
JET_STRING_INTO(jet_rt_handle_display_##name,Message *) \
JET_STRING_INTO(jet_rt_handle_debug_##name,Message *)
MESSAGE_API(text_error,message); MESSAGE_API(utf8_error,message); MESSAGE_API(range_error,reason);
extern Field *jet_rt_record_new_field_error(Text *,Text *);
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
static void watch_text(Text *t) { watch((char *)(t)-8,104,8); if((const char *)t->data!=(const char *)t+32) watch(t->data,t->capacity,1); }
static void done(void) { assert(intercepted>0); for(size_t i=0;i<count;++i) assert(watched[i].frees==1); count=0; }
static Text *text(const char *s) { return jet_rt_string_from_static(s,(int64_t)strlen(s)); }
static void text_is(Text *t,const char *s) { assert(t->length==(int64_t)strlen(s)); assert(memcmp(t->data,s,(size_t)t->length)==0); }
static void value_is(const JetString *v,const char *s) { assert(jet_string_len(v)==(int64_t)strlen(s)); assert(memcmp(jet_string_data(v),s,strlen(s))==0); }
static void drop_value(JetString *v) { jet_rt_string_drop((Text *)(void *)v); }
// Whether render `v` is owned by text `t`: one more owner of its bytes.
static bool owned_by(const JetString *v,Text *t) { return jet_string_is_owned(v) && jet_string_owner(v)==(uint64_t)(uintptr_t)t && jet_string_data(v)==t->data; }
// An owned copy whose first byte differs, for inequality probes on shared texts.
static Text *flipped(Text *t) {
    unsigned char b[32]; assert(t->length>0 && t->length<=32); memcpy(b,t->data,(size_t)t->length); b[0]^=1;
    Text *c=jet_rt_string_from_static(b,t->length); assert(c!=t && c->length==t->length && memcmp(c->data,b,(size_t)t->length)==0 && owners(c)==1); return c;
}
typedef struct {
    Message *(*new_value)(Text *), *(*clone)(Message *);
    void (*drop)(Message *); bool (*eq)(Message *,Message *);
    JetString (*get)(Message *), (*show)(Message *), (*display)(Message *), (*debug)(Message *);
} MessageAPI;
#define API(name,field) {jet_rt_record_new_##name,jet_rt_handle_clone_##name,jet_rt_handle_drop_##name,jet_rt_handle_eq_##name,jet_rt_record_get_##name##_##field,jet_rt_handle_show_##name,jet_rt_handle_display_##name,jet_rt_handle_debug_##name}
static void messages(MessageAPI api) {
    const char *goldens[]={"","plain","\xcf\x80\n`quoted`","a message long enough to share"};
    for(size_t i=0;i<4;++i) {
        Text *input=text(goldens[i]); Message *a=api.new_value(input), *b=api.clone(a);
        assert(a!=b && a->message==input && b->message==input && owners(input)==3 && api.eq(a,b) && api.eq(a,a));
        jet_rt_string_drop(input);
        Text *m=a->message; JetString g=api.get(a), s=api.show(a), d=api.display(a), dbg=api.debug(a);
        // A short message reads and renders inline; a long one reads and
        // renders as one more owner of it.
        bool shared=strlen(goldens[i])>JET_STRING_INLINE_MAX;
        if(shared) assert(owned_by(&g,m) && owned_by(&s,m) && owned_by(&d,m) && owned_by(&dbg,m) && owners(m)==6);
        else assert(jet_string_is_inline(&g) && jet_string_is_inline(&s) && jet_string_is_inline(&d) && jet_string_is_inline(&dbg) && owners(m)==2);
        text_is(m,goldens[i]); value_is(&g,goldens[i]); value_is(&s,goldens[i]); value_is(&d,goldens[i]); value_is(&dbg,goldens[i]);
        if(b->message->length) { Text *flip=b->message; b->message=flipped(flip); assert(!api.eq(a,b)); jet_rt_string_drop(b->message); b->message=flip; }
        Text *saved=b->message; b->message=text("other"); assert(!api.eq(a,b)); jet_rt_string_drop(b->message); b->message=saved;
        watch(a,sizeof(Message),8); watch(b,sizeof(Message),8); watch_text(m);
        api.drop(a); api.drop(b); assert(frees_of(a)==1 && frees_of(b)==1);
        // The last owner frees the message once: a long getter value and its
        // renders outlive the record; a short message goes with the record.
        if(shared) { assert(owners(m)==4 && frees_of((char *)m-8)==0); drop_value(&g); drop_value(&s); drop_value(&d); assert(owners(m)==1 && frees_of((char *)m-8)==0); value_is(&dbg,goldens[i]); drop_value(&dbg); }
        else { assert(frees_of((char *)m-8)==1); value_is(&g,goldens[i]); drop_value(&g); drop_value(&s); drop_value(&d); drop_value(&dbg); }
        done();
    }
    api.drop(NULL);
}
static void fields(void) {
    const char *paths[]={"","x.y","items[0]","\xcf\x80`\n","a.long.path.that.needs.a.heap"};
    const char *goldens[]={"bad","at `x.y`: bad","at `items[0]`: bad","at `\xcf\x80`\n`: bad","at `a.long.path.that.needs.a.heap`: bad"};
    for(size_t i=0;i<5;++i) {
        Text *p=text(paths[i]), *r=text("bad"); Field *a=jet_rt_record_new_field_error(p,r), *b=jet_rt_handle_clone_field_error(a);
        assert(a!=b && a->path==p && b->path==p && a->reason==r && b->reason==r && owners(p)==3 && owners(r)==3);
        jet_rt_string_drop(p); jet_rt_string_drop(r); assert(jet_rt_handle_eq_field_error(a,b));
        Text *fp=a->path, *fr=a->reason; JetString gp=jet_rt_record_get_field_error_path(a), gr=jet_rt_record_get_field_error_reason(a);
        // A short field reads inline; a long one as one more owner of it.
        bool held=strlen(paths[i])>JET_STRING_INLINE_MAX;
        if(held) assert(owned_by(&gp,fp) && owners(fp)==3); else assert(jet_string_is_inline(&gp) && owners(fp)==2);
        assert(jet_string_is_inline(&gr) && owners(fr)==2);
        JetString s=jet_rt_handle_show_field_error(a), d=jet_rt_handle_display_field_error(a), dbg=jet_rt_handle_debug_field_error(a);
        // An empty path renders the reason; any other path builds a new text. A
        // short render is inline; a long one owns its own block.
        if(strlen(goldens[i])<=JET_STRING_INLINE_MAX) assert(jet_string_is_inline(&s) && jet_string_is_inline(&d) && jet_string_is_inline(&dbg));
        else assert(jet_string_is_owned(&s) && jet_string_is_owned(&d) && jet_string_is_owned(&dbg) && jet_string_owner(&s)!=jet_string_owner(&d) && jet_string_owner(&s)!=jet_string_owner(&dbg) && jet_string_owner(&d)!=jet_string_owner(&dbg) && jet_string_owner(&s)!=(uint64_t)(uintptr_t)fp);
        assert(owners(fp)==(held ? 3 : 2) && owners(fr)==2);
        value_is(&s,goldens[i]); value_is(&d,goldens[i]); value_is(&dbg,goldens[i]);
        Text *old=b->path; b->path=text("changed"); assert(!jet_rt_handle_eq_field_error(a,b)); jet_rt_string_drop(b->path); b->path=old;
        old=b->reason; b->reason=flipped(old); assert(!jet_rt_handle_eq_field_error(a,b)); jet_rt_string_drop(b->reason); b->reason=old;
        watch(a,16,8); watch(b,16,8); watch_text(fp); watch_text(fr); jet_string_watch_blocks(&s,watch); jet_string_watch_blocks(&d,watch); jet_string_watch_blocks(&dbg,watch);
        jet_rt_handle_drop_field_error(a); jet_rt_handle_drop_field_error(b);
        assert(frees_of(a)==1 && frees_of(b)==1 && frees_of((char *)fp-8)==(held ? 0u : 1u) && frees_of((char *)fr-8)==1);
        if(held) assert(owners(fp)==1);
        value_is(&gp,paths[i]); value_is(&gr,"bad");
        drop_value(&gp); drop_value(&gr); drop_value(&s); drop_value(&d); drop_value(&dbg); done();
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
