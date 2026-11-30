// Real Jet object client; no providers.
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
typedef struct { unsigned char *data; int64_t length,capacity; } Text;
typedef struct { Text *cert,*key; } Tls;
_Static_assert(sizeof(Tls)==16 && offsetof(Tls,key)==8,"ServerTls16");
extern void jet_rt_alloc_init(void);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Text *jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_drop(Text *);
extern Tls *jet_rt_record_new_jet_http_server_tls(Text *,Text *);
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
static void watch_tls(Tls *t) { watch(t,16,8); watch_text(t->cert); watch_text(t->key); }
static void all_freed(void) { for(size_t i=0;i<count;i++) assert(watched[i].freed==1); count=0; }
static Text *text(const char *s) { return jet_rt_string_from_static(s,(int64_t)strlen(s)); }
static void text_is(Text *t,const char *s) { assert(t->length==(int64_t)strlen(s) && !memcmp(t->data,s,(size_t)t->length)); }
static void value_is(const JetString *v,const char *s) { assert(jet_string_len(v)==(int64_t)strlen(s) && !memcmp(jet_string_data(v),s,strlen(s))); }
// A getter gives the stored text as a String value: inline when it is short,
// else one more owner of the stored block.
static int64_t getter_is(const JetString *v,Text *stored,const char *s) {
    value_is(v,s);
    if(strlen(s)<=JET_STRING_INLINE_MAX) { assert(jet_string_is_inline(v)); return 0; }
    assert(jet_string_owner(v)==(uint64_t)(uintptr_t)stored); return 1;
}
static void run(const char *cert,const char *key) {
    Text *c=text(cert),*k=text(key); Tls *a=jet_rt_record_new_jet_http_server_tls(c,k),*b=jet_rt_handle_clone_jet_http_server_tls(a);
    JetString cg=jet_rt_record_get_jet_http_server_tls_cert_pem(a),kg=jet_rt_record_get_jet_http_server_tls_key_pem(a),cg2=jet_rt_record_get_jet_http_server_tls_cert_pem(a);
    // Records are reallocated; constructor and clone share each text by owner count.
    assert(a!=b && c==a->cert && k==a->key && a->cert==b->cert && a->key==b->key);
    int64_t cn=getter_is(&cg,a->cert,cert)+getter_is(&cg2,a->cert,cert), kn=getter_is(&kg,a->key,key);
    assert(owners(c)==3+cn && owners(k)==3+kn);
    text_is(c,cert); text_is(k,key); text_is(a->cert,cert); text_is(a->key,key); text_is(b->cert,cert); text_is(b->key,key);
    watch_text(c); watch_text(k); watch_tls(a); watch_tls(b);
    jet_rt_string_drop(c); jet_rt_string_drop(k); jet_rt_handle_drop_jet_http_server_tls(a);
    assert(owners(b->cert)==1+cn && owners(b->key)==1+kn);
    text_is(b->cert,cert); text_is(b->key,key); value_is(&cg,cert); value_is(&kg,key); value_is(&cg2,cert);
    jet_rt_handle_drop_jet_http_server_tls(b); jet_rt_string_drop((Text *)(void *)&cg); jet_rt_string_drop((Text *)(void *)&kg); jet_rt_string_drop((Text *)(void *)&cg2); all_freed();
}
int main(void) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init(); run("-----BEGIN CERTIFICATE-----\ncert\n-----END CERTIFICATE-----", "-----BEGIN PRIVATE KEY-----\nkey\n-----END PRIVATE KEY-----");
    run("",""); run("arbitrary certificate text","caf\xc3\xa9 key"); jet_rt_handle_drop_jet_http_server_tls(NULL);
    puts("http server tls: borrowed ctor + deep owners + fresh getters ok"); return 0;
}
