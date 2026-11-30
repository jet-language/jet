// Real Jet object client; no providers.
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
typedef struct { unsigned char *data; int64_t length,capacity; } Text;
typedef struct { JetString cert,key; } Tls;
_Static_assert(sizeof(Tls)==48 && offsetof(Tls,key)==24,"ServerTls48");
extern void jet_rt_alloc_init(void);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Text *jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_drop(Text *);
extern Tls *jet_rt_record_new_jet_http_server_tls(const JetString *,const JetString *);
extern Tls *jet_rt_handle_clone_jet_http_server_tls(Tls *);
extern void jet_rt_handle_drop_jet_http_server_tls(Tls *);
JET_STRING_INTO(jet_rt_record_get_jet_http_server_tls_cert_pem,Tls *)
JET_STRING_INTO(jet_rt_record_get_jet_http_server_tls_key_pem,Tls *)
static struct { void *p; int64_t n,a; unsigned freed; } watched[28];
static size_t count;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *p,int64_t n,int64_t a) {
    for(size_t i=0;i<count;i++) if(watched[i].p==p) assert(n==watched[i].n && a==watched[i].a && ++watched[i].freed==1);
}
static void watch(void *p,int64_t n,int64_t a) {
    assert(p && count<28); watched[count].p=p; watched[count].n=n; watched[count].a=a; watched[count++].freed=0;
}
static void watch_text(Text *t) { watch((char *)(t)-8,104,8); if((const char *)t->data!=(const char *)t+32) watch(t->data,t->capacity,1); }
// Heap text is [count][data,len,cap,cache]; the owner count is the word before.
static int64_t owners(Text *t) { return *(int64_t *)((char *)t-8)&INT64_C(0x3fffffffffffffff); }
static void watch_tls(Tls *t) { watch(t,48,8); }
static void all_freed(void) { for(size_t i=0;i<count;i++) assert(watched[i].freed==1); count=0; }
static Text *text(const char *s) { return jet_rt_string_from_static(s,(int64_t)strlen(s)); }
// A String value holds the text `s`: inline when it fits, and past the
// compact range an owner of the source handle `t` itself (no copy).
static void value_is(const JetString *v,Text *t,const char *s) {
    int64_t n=(int64_t)strlen(s);
    assert(jet_string_len(v)==n && !memcmp(jet_string_data(v),s,(size_t)n));
    if(n<=JET_STRING_INLINE_MAX) assert(jet_string_is_inline(v));
    if(n>40) assert(jet_string_is_owned(v) && jet_string_owner(v)==(uint64_t)(uintptr_t)t);
}
static void run(const char *cert,const char *key) {
    Text *c=text(cert),*k=text(key); JetString cv=jet_string_of_handle(c),kv=jet_string_of_handle(k);
    Tls *a=jet_rt_record_new_jet_http_server_tls(&cv,&kv),*b=jet_rt_handle_clone_jet_http_server_tls(a);
    JetString cg=jet_rt_record_get_jet_http_server_tls_cert_pem(a),kg=jet_rt_record_get_jet_http_server_tls_key_pem(a),cg2=jet_rt_record_get_jet_http_server_tls_cert_pem(a);
    // Records are reallocated; constructor, clone and getters share a long
    // text's owner by count and hold a short one inline.
    assert(a!=b);
    value_is(&a->cert,c,cert); value_is(&a->key,k,key); value_is(&b->cert,c,cert); value_is(&b->key,k,key);
    value_is(&cg,c,cert); value_is(&kg,k,key); value_is(&cg2,c,cert);
    if(strlen(cert)>40) assert(owners(c)==5);
    if(strlen(key)>40) assert(owners(k)==4);
    watch_text(c); watch_text(k); watch_tls(a); watch_tls(b);
    jet_string_watch_blocks(&a->cert,watch); jet_string_watch_blocks(&a->key,watch);
    jet_string_watch_blocks(&cg,watch); jet_string_watch_blocks(&kg,watch); jet_string_watch_blocks(&cg2,watch);
    jet_rt_string_drop(c); jet_rt_string_drop(k); jet_rt_handle_drop_jet_http_server_tls(a);
    if(strlen(cert)>40) assert(owners(c)==3);
    if(strlen(key)>40) assert(owners(k)==2);
    value_is(&b->cert,c,cert); value_is(&b->key,k,key); value_is(&cg,c,cert); value_is(&kg,k,key); value_is(&cg2,c,cert);
    jet_rt_handle_drop_jet_http_server_tls(b);
    jet_rt_string_drop((Text *)(void *)&cg); jet_rt_string_drop((Text *)(void *)&kg); jet_rt_string_drop((Text *)(void *)&cg2); all_freed();
}
int main(void) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init(); run("-----BEGIN CERTIFICATE-----\ncert\n-----END CERTIFICATE-----", "-----BEGIN PRIVATE KEY-----\nkey\n-----END PRIVATE KEY-----");
    run("",""); run("arbitrary certificate text","caf\xc3\xa9 key"); jet_rt_handle_drop_jet_http_server_tls(NULL);
    puts("http server tls: borrowed ctor + deep owners + fresh getters ok"); return 0;
}
