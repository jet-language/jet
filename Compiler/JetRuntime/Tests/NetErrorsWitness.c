// Link the real Jet object. This is not a provider.
// Native layout mirrors CoreEnumABI.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
#include "JetCoreLayout.h"
typedef struct { unsigned char *data; int64_t length,capacity,cache; } Text;
typedef struct { JetString operation; int64_t address_present; JetString address; int64_t name_present; JetString name; JetString message; int64_t present,code; } Detail;
typedef struct { int64_t tag; JetString text; } DNS;
typedef struct { int64_t tag; void *payload; } Error;
_Static_assert(sizeof(Detail)==JET_LAYOUT_NET_DETAIL_BYTES && offsetof(Detail,address)==JET_LAYOUT_NET_DETAIL_ADDRESS && offsetof(Detail,name)==JET_LAYOUT_NET_DETAIL_NAME && offsetof(Detail,message)==JET_LAYOUT_NET_DETAIL_MESSAGE && offsetof(Detail,code)==JET_LAYOUT_NET_DETAIL_OS_CODE, "Net Detail128");
_Static_assert(sizeof(DNS)==32 && offsetof(DNS,text)==8, "CoreEnumABI NET_DNS");
_Static_assert(sizeof(Error)==16 && offsetof(Error,payload)==8, "Net Error16");
extern void jet_rt_alloc_init(void);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Text *jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_from_static_into(JetString *,const void *,int64_t);
extern void jet_rt_string_drop(Text *);
extern int64_t jet_int_owned_from_i64(int64_t);
extern int64_t jet_int_owned_to_i64(int64_t);
extern int64_t jet_int_add(int64_t,int64_t);
extern void jet_rt_int_drop(int64_t);
extern Detail *jet_rt_record_new_jet_net_error_detail(const JetString *,const JetString **,const JetString **,const JetString *,const int64_t *);
extern Detail *jet_rt_handle_clone_jet_net_error_detail(Detail *);
extern void jet_rt_handle_drop_jet_net_error_detail(Detail *);
extern bool jet_rt_handle_eq_jet_net_error_detail(Detail *,Detail *);
JET_STRING_INTO(jet_rt_record_get_jet_net_error_detail_operation,Detail *)
JET_STRING_INTO(jet_rt_record_get_jet_net_error_detail_message,Detail *)
extern int64_t jet_rt_record_get_jet_net_error_detail_address_into(JetString *,Detail *);
extern int64_t jet_rt_record_get_jet_net_error_detail_name_into(JetString *,Detail *);
extern int64_t jet_rt_record_get_jet_net_error_detail_os_code(Detail *,int64_t *);
extern DNS *jet_rt_record_new_jet_net_dns_error_not_found(JetString *);
extern DNS *jet_rt_record_new_jet_net_dns_error_failure(JetString *);
JET_STRING_INTO(jet_rt_record_get_jet_net_dns_error_not_found,DNS *)
JET_STRING_INTO(jet_rt_record_get_jet_net_dns_error_failure,DNS *)
extern int64_t jet_rt_record_tag_jet_net_dns_error(DNS *);
extern DNS *jet_rt_handle_clone_jet_net_dns_error(DNS *);
extern void jet_rt_handle_drop_jet_net_dns_error(DNS *);
extern bool jet_rt_handle_eq_jet_net_dns_error(DNS *,DNS *);
extern Error *jet_rt_handle_clone_jet_net_error(Error *);
extern void jet_rt_handle_drop_jet_net_error(Error *);
extern bool jet_rt_handle_eq_jet_net_error(Error *,Error *);
extern int64_t jet_rt_record_tag_jet_net_error(Error *);
JET_STRING_INTO(jet_rt_handle_show_jet_net_error,Error *)
JET_STRING_INTO(jet_rt_handle_display_jet_net_error,Error *)
JET_STRING_INTO(jet_rt_handle_debug_jet_net_error,Error *)
#define DETAIL_VARIANTS(X) X(invalid_input) X(permission_denied) X(address_in_use) X(address_unavailable) X(connection_refused) X(connection_reset) X(not_connected) X(closed) X(timeout) X(canceled) X(unsupported) X(tls) X(protocol) X(other)
#define DECLARE(NAME) extern Error *jet_rt_record_new_jet_net_error_##NAME(Detail *); extern Detail *jet_rt_record_get_jet_net_error_##NAME(Error *);
DETAIL_VARIANTS(DECLARE)
#undef DECLARE
extern Error *jet_rt_record_new_jet_net_error_dns(DNS *);
extern DNS *jet_rt_record_get_jet_net_error_dns(Error *);
#define NEW(NAME) jet_rt_record_new_jet_net_error_##NAME,
static Error *(*const constructors[])(Detail *)={DETAIL_VARIANTS(NEW)};
#undef NEW
#define GET(NAME) jet_rt_record_get_jet_net_error_##NAME,
static Detail *(*const getters[])(Error *)={DETAIL_VARIANTS(GET)};
#undef GET
static const int64_t tags[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13}; // DNS is 14
// The detail message is long enough to own a heap text, so carriers, clones
// and renders share it by count; operation, address and name are inline.
#define MESSAGE "failure λ: the remote endpoint closed the connection early"
static struct { void *pointer; int64_t bytes,align; unsigned frees; } watched[128];
static size_t watched_count;
static unsigned intercepted;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *p,int64_t bytes,int64_t align) {
    ++intercepted;
    for(size_t i=0;i<watched_count;++i) if(watched[i].pointer==p) {
        assert(bytes==watched[i].bytes && align==watched[i].align && ++watched[i].frees==1);
    }
}
// Texts are shared by refcount, so carriers and their clones can name one text
// block: it is watched once and must be freed exactly once.
static void watch(void *p,int64_t bytes,int64_t align) {
    assert(p && watched_count<128);
    for(size_t i=0;i<watched_count;++i) if(watched[i].pointer==p) { assert(watched[i].bytes==bytes && watched[i].align==align); return; }
    watched[watched_count].pointer=p; watched[watched_count].bytes=bytes; watched[watched_count].align=align; watched[watched_count++].frees=0;
}
static int64_t owners(Text *t) { return *(int64_t *)((char *)t-8) & 0x3fffffffffffffff; }
static Text *owner_of(const JetString *v) { assert(jet_string_is_owned(v)); return (Text *)(uintptr_t)jet_string_owner(v); }
static void watch_detail(Detail *d) {
    watch(d,sizeof(Detail),8);
    jet_string_watch_blocks(&d->operation,watch); jet_string_watch_blocks(&d->address,watch); jet_string_watch_blocks(&d->name,watch); jet_string_watch_blocks(&d->message,watch);
}
static void watch_error(Error *e) { watch(e,16,8); if(e->tag==14) { DNS *d=e->payload; watch(d,sizeof(DNS),8); jet_string_watch_blocks(&d->text,watch); } else watch_detail(e->payload); }
static Text *text(const char *s) { return jet_rt_string_from_static(s,(int64_t)strlen(s)); }
static JetString value(const char *s) { JetString v; jet_rt_string_from_static_into(&v,s,(int64_t)strlen(s)); return v; }
static void value_is(const JetString *v,const char *s) { assert(jet_string_len(v)==(int64_t)strlen(s)); assert(!memcmp(jet_string_data(v),s,strlen(s))); }
// An absent optional slot holds the empty inline value.
static void absent(const JetString *v) { assert(jet_string_is_inline(v) && jet_string_len(v)==0); }
// Swaps in a String value of the slot's bytes with the first one flipped and checks the probe fails.
static void probe_value(JetString *slot,bool (*differs)(void *,void *),void *a,void *b) {
    JetString shared=*slot; char bytes[128]; int64_t length=jet_string_len(&shared); assert(length>0 && length<=128);
    memcpy(bytes,jet_string_data(&shared),(size_t)length); bytes[0]^=1;
    jet_rt_string_from_static_into(slot,bytes,length);
    assert(!memcmp(jet_string_data(slot),bytes,(size_t)length) && differs(a,b));
    jet_rt_string_drop((Text *)(void *)slot); *slot=shared;
}
static bool detail_differs(void *a,void *b) { return !jet_rt_handle_eq_jet_net_error_detail(a,b); }
static bool error_differs(void *a,void *b) { return !jet_rt_handle_eq_jet_net_error(a,b); }
static bool dns_differs(void *a,void *b) { return !jet_rt_handle_eq_jet_net_dns_error(a,b); }
// Two renders never share one block: each owned render has its own owner.
static bool apart(const JetString *x,const JetString *y) { return !jet_string_is_owned(x) || !jet_string_is_owned(y) || jet_string_owner(x)!=jet_string_owner(y); }
// Detail and DNS-failure renders give the stored message as a String value:
// inline when it is short, else one more owner of it. DNS not-found builds a new text.
static void render(Error *e,const char *s,Text *shared) {
    int64_t before=shared ? owners(shared) : 0;
    bool held=shared && strlen(s)>JET_STRING_INLINE_MAX;
    JetString a=jet_rt_handle_show_jet_net_error(e), b=jet_rt_handle_display_jet_net_error(e), c=jet_rt_handle_debug_jet_net_error(e);
    uint64_t owner=(uint64_t)(uintptr_t)shared;
    if(held) assert(jet_string_owner(&a)==owner && jet_string_owner(&b)==owner && jet_string_owner(&c)==owner && owners(shared)==before+3);
    else assert(apart(&a,&b) && apart(&b,&c) && apart(&a,&c) && (!shared || owners(shared)==before));
    value_is(&a,s); value_is(&b,s); value_is(&c,s);
    jet_rt_string_drop((Text *)(void *)&a); jet_rt_string_drop((Text *)(void *)&b); jet_rt_string_drop((Text *)(void *)&c);
    if(shared) assert(owners(shared)==before);
}
static Detail *detail(const char *address,const char *name,const int64_t *code) {
    JetString op=value("connect"), msg=value(MESSAGE), addr=value(address ? address : ""), nm=value(name ? name : "");
    const JetString *addr_ref=&addr, *nm_ref=&nm;
    Detail *d=jet_rt_record_new_jet_net_error_detail(&op,address ? &addr_ref : NULL,name ? &nm_ref : NULL,&msg,code);
    assert(jet_string_is_inline(&d->operation) && !memcmp(&d->operation,&op,sizeof op));
    assert(jet_string_owner(&d->message)==jet_string_owner(&msg) && owners(owner_of(&msg))==2);
    if(address) assert(d->address_present==1 && !memcmp(&d->address,&addr,sizeof addr)); else { assert(d->address_present==0); absent(&d->address); }
    if(name) assert(d->name_present==1 && !memcmp(&d->name,&nm,sizeof nm)); else { assert(d->name_present==0); absent(&d->name); }
    jet_rt_string_drop((Text *)(void *)&op); jet_rt_string_drop((Text *)(void *)&msg); jet_rt_string_drop((Text *)(void *)&addr); jet_rt_string_drop((Text *)(void *)&nm);
    assert(owners(owner_of(&d->message))==1);
    return d;
}
static void truth(void) {
    int64_t zero=jet_int_owned_from_i64(0);
    Detail *a=detail("address","name",&zero), *b=jet_rt_handle_clone_jet_net_error_detail(a);
    assert(jet_rt_handle_eq_jet_net_error_detail(a,a) && jet_rt_handle_eq_jet_net_error_detail(a,b));
    assert(!memcmp(&a->operation,&b->operation,sizeof(JetString)) && !memcmp(&a->address,&b->address,sizeof(JetString)) && !memcmp(&a->name,&b->name,sizeof(JetString)));
    assert(jet_string_owner(&a->message)==jet_string_owner(&b->message) && owners(owner_of(&a->message))==2);
    JetString *slots[]={&b->operation,&b->address,&b->name,&b->message};
    for(size_t i=0;i<4;++i) probe_value(slots[i],detail_differs,a,b);
    b->present=0; assert(!jet_rt_handle_eq_jet_net_error_detail(a,b)); b->present=1;
    b->code=1; assert(!jet_rt_handle_eq_jet_net_error_detail(a,b)); b->code=0;
    b->address_present=0; assert(!jet_rt_handle_eq_jet_net_error_detail(a,b)); b->address_present=1;
    b->name_present=0; assert(!jet_rt_handle_eq_jet_net_error_detail(a,b)); b->name_present=1;
    jet_rt_handle_drop_jet_net_error_detail(a); jet_rt_handle_drop_jet_net_error_detail(b);
    a=detail(NULL,NULL,NULL); b=detail("","",NULL); assert(!jet_rt_handle_eq_jet_net_error_detail(a,b));
    JetString out={99,99,99}; int64_t code=99;
    assert(!jet_rt_record_get_jet_net_error_detail_address_into(&out,a) && out.w0==99 && out.w1==99 && out.w2==99);
    assert(!jet_rt_record_get_jet_net_error_detail_name_into(&out,a) && out.w0==99 && out.w1==99 && out.w2==99);
    assert(!jet_rt_record_get_jet_net_error_detail_os_code(a,&code) && code==99);
    Detail *c=jet_rt_handle_clone_jet_net_error_detail(a); a->code=12; c->code=13; assert(jet_rt_handle_eq_jet_net_error_detail(a,c));
    Detail *present=detail(NULL,NULL,&zero); assert(!jet_rt_handle_eq_jet_net_error_detail(a,present));
    jet_rt_handle_drop_jet_net_error_detail(a); jet_rt_handle_drop_jet_net_error_detail(b); jet_rt_handle_drop_jet_net_error_detail(c); jet_rt_handle_drop_jet_net_error_detail(present);
    jet_rt_int_drop(zero);
}
static void all_variants(void) {
    int64_t max=jet_int_owned_from_i64(INT64_MAX);
    for(size_t i=0;i<14;++i) {
        Detail *d=detail("address","name",&max); Error *a=constructors[i](d);
        assert(a->payload==d && jet_rt_record_tag_jet_net_error(a)==tags[i]);
        Error *b=jet_rt_handle_clone_jet_net_error(a); Detail *g=getters[i](a);
        assert(b!=a && b->payload!=d && g!=d && jet_rt_handle_eq_jet_net_error(a,b));
        Text *shared=owner_of(&d->message);
        assert(jet_string_owner(&((Detail *)b->payload)->message)==(uintptr_t)shared && jet_string_owner(&g->message)==(uintptr_t)shared && owners(shared)==3);
        assert(jet_rt_handle_eq_jet_net_error_detail(d,g));
        b->tag=(b->tag+1)%15; assert(!jet_rt_handle_eq_jet_net_error(a,b)); b->tag=tags[i];
        probe_value(&((Detail *)b->payload)->message,error_differs,a,b);
        render(a,MESSAGE,shared); jet_rt_handle_drop_jet_net_error(a); assert(owners(shared)==2); value_is(&g->message,MESSAGE);
        render(b,MESSAGE,shared); jet_rt_handle_drop_jet_net_error(b); assert(owners(shared)==1); jet_rt_handle_drop_jet_net_error_detail(g);
    }
    // A DNS text is a String value in its carrier: the short ones inline, the
    // long failure one more owner of the caller's text.
    for(int64_t round=0;round<3;++round) {
        int64_t tag=round==0 ? 0 : 1;
        const char *said=round==0 ? "λ.example`" : round==1 ? "DNS failed λ" : "DNS failed λ: every resolver answered SERVFAIL";
        bool longer=strlen(said)>JET_STRING_INLINE_MAX;
        Text *s=text(said);
        DNS *d=tag==0 ? jet_rt_record_new_jet_net_dns_error_not_found(JET_STRING_ARG(s)) : jet_rt_record_new_jet_net_dns_error_failure(JET_STRING_ARG(s));
        assert(jet_rt_record_tag_jet_net_dns_error(d)==tag); value_is(&d->text,said);
        if(longer) assert(jet_string_owner(&d->text)==(uintptr_t)s && owners(s)==2); else assert(jet_string_is_inline(&d->text) && owners(s)==1);
        jet_rt_string_drop(s); if(longer) assert(owners(s)==1);
        DNS *copy=jet_rt_handle_clone_jet_net_dns_error(d); assert(copy!=d && jet_rt_handle_eq_jet_net_dns_error(copy,d)); value_is(&copy->text,said);
        if(longer) assert(jet_string_owner(&copy->text)==(uintptr_t)s && owners(s)==2); else assert(!memcmp(&copy->text,&d->text,sizeof(JetString)));
        copy->tag^=1; assert(!jet_rt_handle_eq_jet_net_dns_error(copy,d)); copy->tag^=1;
        probe_value(&copy->text,dns_differs,copy,d);
        JetString g=tag==0 ? jet_rt_record_get_jet_net_dns_error_not_found(d) : jet_rt_record_get_jet_net_dns_error_failure(d);
        value_is(&g,said);
        if(longer) assert(jet_string_owner(&g)==(uintptr_t)s && owners(s)==3); else assert(jet_string_is_inline(&g));
        jet_rt_string_drop((Text *)(void *)&g); if(longer) assert(owners(s)==2);
        Error *e=jet_rt_record_new_jet_net_error_dns(d); assert(e->payload==d && jet_rt_record_tag_jet_net_error(e)==14);
        DNS *payload=jet_rt_record_get_jet_net_error_dns(e); Error *clone=jet_rt_handle_clone_jet_net_error(e);
        assert(payload!=d && jet_rt_handle_eq_jet_net_dns_error(payload,d) && jet_rt_handle_eq_jet_net_error(e,clone)); value_is(&payload->text,said);
        if(longer) assert(owners(s)==4);
        render(e,tag==0 ? "DNS name not found: `λ.example``" : said,longer ? s : NULL);
        jet_rt_handle_drop_jet_net_error(e); assert(jet_rt_handle_eq_jet_net_dns_error(payload,copy));
        jet_rt_handle_drop_jet_net_error(clone); jet_rt_handle_drop_jet_net_dns_error(payload);
        if(longer) assert(owners(s)==1);
        jet_rt_handle_drop_jet_net_dns_error(copy);
    }
    jet_rt_int_drop(max);
}
int main(int argc,char **argv) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    if(argc==2) {
        if(!strcmp(argv[1],"wrong-variant")) {
            int64_t zero=jet_int_owned_from_i64(0); Error *e=jet_rt_record_new_jet_net_error_invalid_input(detail(NULL,NULL,&zero));
            (void)jet_rt_record_get_jet_net_error_other(e);
        } else if(!strcmp(argv[1],"wrong-dns-variant")) {
            Text *name=text("example"); DNS *dns=jet_rt_record_new_jet_net_dns_error_not_found(JET_STRING_ARG(name));
            (void)jet_rt_record_get_jet_net_dns_error_failure(dns);
        } else if(!strcmp(argv[1],"native-overflow")) {
            int64_t max=jet_int_owned_from_i64(INT64_MAX), one=jet_int_owned_from_i64(1), wide=jet_int_add(max,one);
            (void)detail(NULL,NULL,&wide);
        } else { fputs("unknown mode\n",stderr); return 2; }
        fputs("required stop returned\n",stderr); return 1;
    }
    truth(); all_variants();
    int64_t min=jet_int_owned_from_i64(INT64_MIN);
    Error *a=jet_rt_record_new_jet_net_error_other(detail("address","name",&min)); jet_rt_int_drop(min);
    Error *b=jet_rt_handle_clone_jet_net_error(a); Detail *g=jet_rt_record_get_jet_net_error_other(a), *d=a->payload;
    // Inline fields read as copies; the long message reads as one more owner
    // of the detail's message text.
    Text *shared=owner_of(&g->message); int64_t held=owners(shared);
    JetString op=jet_rt_record_get_jet_net_error_detail_operation(g), msg=jet_rt_record_get_jet_net_error_detail_message(g), addr, name;
    assert(jet_rt_record_get_jet_net_error_detail_address_into(&addr,g)==1 && jet_rt_record_get_jet_net_error_detail_name_into(&name,g)==1);
    value_is(&op,"connect"); value_is(&msg,MESSAGE); value_is(&addr,"address"); value_is(&name,"name");
    assert(jet_string_is_inline(&op) && jet_string_is_inline(&addr) && jet_string_is_inline(&name));
    assert(jet_string_owner(&msg)==(uintptr_t)shared && owners(shared)==held+1 && jet_string_data(&msg)==shared->data);
    int64_t code=0,code2=0; assert(jet_rt_record_get_jet_net_error_detail_os_code(g,&code)==1 && jet_rt_record_get_jet_net_error_detail_os_code(g,&code2)==1);
    assert(code!=code2 && jet_int_owned_to_i64(code)==INT64_MIN && jet_int_owned_to_i64(code2)==INT64_MIN);
    jet_rt_int_drop(code); jet_rt_int_drop(code2);
    assert(d!=g && !memcmp(&d->operation,&g->operation,sizeof(JetString)));
    assert(!memcmp(&d->address,&g->address,sizeof(JetString)) && !memcmp(&d->name,&g->name,sizeof(JetString)) && jet_string_owner(&d->message)==jet_string_owner(&g->message));
    Text *s=text("watched.example"); DNS *dns=jet_rt_record_new_jet_net_dns_error_not_found(JET_STRING_ARG(s)); jet_rt_string_drop(s);
    Error *dns_error=jet_rt_record_new_jet_net_error_dns(dns), *dns_clone=jet_rt_handle_clone_jet_net_error(dns_error);
    // No more allocations while these tracked owners are being destroyed.
    watch_error(a); watch_error(b); watch_detail(g); jet_string_watch_blocks(&msg,watch); watch_error(dns_error); watch_error(dns_clone);
    jet_rt_handle_drop_jet_net_error(a); value_is(&g->message,MESSAGE); value_is(&((Detail *)b->payload)->message,MESSAGE);
    value_is(&op,"connect"); value_is(&addr,"address"); value_is(&name,"name"); value_is(&msg,MESSAGE);
    jet_rt_handle_drop_jet_net_error(b); jet_rt_handle_drop_jet_net_error_detail(g);
    jet_rt_string_drop((Text *)(void *)&op); jet_rt_string_drop((Text *)(void *)&msg); jet_rt_string_drop((Text *)(void *)&addr); jet_rt_string_drop((Text *)(void *)&name);
    jet_rt_handle_drop_jet_net_error(dns_error); value_is(&((DNS *)dns_clone->payload)->text,"watched.example"); jet_rt_handle_drop_jet_net_error(dns_clone);
    assert(intercepted>0 && watched_count>0); for(size_t i=0;i<watched_count;++i) assert(watched[i].frees==1);
    jet_rt_handle_drop_jet_net_error(NULL); jet_rt_handle_drop_jet_net_error_detail(NULL); jet_rt_handle_drop_jet_net_dns_error(NULL);
    puts("NetErrors ownership/equality/render OK"); return 0;
}
