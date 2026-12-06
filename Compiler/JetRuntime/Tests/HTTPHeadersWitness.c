// Real Jet-object client, no runtime provider mocks.
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
typedef struct { unsigned char *data; int64_t length,capacity; } Text;
typedef struct { JetString name,value; } Entry;
typedef struct { int64_t length,capacity; Entry *data; } Headers;
_Static_assert(sizeof(Headers)==24 && offsetof(Headers,data)==16,"DataABI sequence24");
_Static_assert(sizeof(Entry)==48 && offsetof(Entry,value)==24,"HTTP header entry48");
extern void jet_rt_alloc_init(void);
extern void *jet_rt_alloc(int64_t,int64_t);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern void jet_rt_string_from_static_into(JetString *,const void *,int64_t);
extern Headers *jet_rt_handle_clone_jet_http_headers(Headers *);
extern void jet_rt_handle_drop_jet_http_headers(Headers *);
extern bool jet_rt_handle_eq_jet_http_headers(Headers *,Headers *);
static struct { void *p; int64_t n,a; unsigned freed; } watched[48];
static size_t count;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *p,int64_t n,int64_t a) {
    for(size_t i=0;i<count;i++) if(watched[i].p==p) {
        assert(n==watched[i].n && a==watched[i].a && ++watched[i].freed==1);
    }
}
static void watch(void *p,int64_t n,int64_t a) {
    assert(p && count<48); watched[count].p=p; watched[count].n=n; watched[count].a=a; watched[count++].freed=0;
}
// Heap text is [count][data,len,cap,cache]; the owner count is the word before.
static int64_t owners(const JetString *v) { return *(int64_t *)((char *)(uintptr_t)jet_string_owner(v)-8)&INT64_C(0x3fffffffffffffff); }
static void watch_headers(Headers *h) {
    watch(h,24,8); if(h->capacity) watch(h->data,h->capacity*48,8);
    for(int64_t i=0;i<h->length;i++) { jet_string_watch_blocks(&h->data[i].name,watch); jet_string_watch_blocks(&h->data[i].value,watch); }
}
static void all_freed(void) { for(size_t i=0;i<count;i++) assert(watched[i].freed==1); count=0; }
static void value_is(const JetString *v,const char *s) { assert(jet_string_len(v)==(int64_t)strlen(s) && !memcmp(jet_string_data(v),s,strlen(s))); }
static Headers *headers(int64_t capacity) {
    Headers *h=jet_rt_alloc(24,8); h->length=0; h->capacity=capacity;
    h->data=capacity?jet_rt_alloc(capacity*48,8):(void *)(uintptr_t)8; return h;
}
static void entry(Headers *h,const char *name,const char *value) {
    assert(h->length<h->capacity);
    jet_rt_string_from_static_into(&h->data[h->length].name,name,(int64_t)strlen(name));
    jet_rt_string_from_static_into(&h->data[h->length++].value,value,(int64_t)strlen(value));
}
#define LONG_VALUE "text/html, application/xhtml+xml, application/xml;q=0.9"
int main(void) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    Headers *empty=headers(0),*empty_copy=jet_rt_handle_clone_jet_http_headers(empty);
    assert(empty!=empty_copy && empty_copy->length==0 && empty_copy->capacity==0);
    assert(jet_rt_handle_eq_jet_http_headers(empty,empty_copy));
    watch_headers(empty); watch_headers(empty_copy);
    jet_rt_handle_drop_jet_http_headers(empty); jet_rt_handle_drop_jet_http_headers(empty_copy); all_freed();
    Headers *a=headers(7); entry(a,"X-Repeat","first"); entry(a,"X-Repeat",""); entry(a,"Mixed-Case","caf\xc3\xa9"); entry(a,"Accept",LONG_VALUE);
    Headers *b=jet_rt_handle_clone_jet_http_headers(a);
    assert(b!=a && b->data!=a->data && b->length==4 && b->capacity==4);
    assert(jet_rt_handle_eq_jet_http_headers(a,b) && jet_rt_handle_eq_jet_http_headers(b,a));
    // The clone owns a new entry buffer: short names and values are inline
    // copies, and the long value shares a's owner by count.
    for(int i=0;i<3;i++) { assert(jet_string_is_inline(&b->data[i].name) && jet_string_is_inline(&b->data[i].value) && !memcmp(&a->data[i],&b->data[i],sizeof(Entry))); }
    assert(jet_string_is_owned(&a->data[3].value) && jet_string_owner(&a->data[3].value)==jet_string_owner(&b->data[3].value) && owners(&a->data[3].value)==2);
    Headers *different=headers(4); entry(different,"x-Repeat","first"); entry(different,"X-Repeat",""); entry(different,"Mixed-Case","caf\xc3\xa9"); entry(different,"Accept",LONG_VALUE);
    assert(!jet_rt_handle_eq_jet_http_headers(a,different));
    ((unsigned char *)&different->data[0].name)[0]='X'; assert(jet_rt_handle_eq_jet_http_headers(a,different));
    Entry swap=different->data[0]; different->data[0]=different->data[1]; different->data[1]=swap;
    assert(!jet_rt_handle_eq_jet_http_headers(a,different));
    different->length=2; assert(!jet_rt_handle_eq_jet_http_headers(a,different)); different->length=4;
    watch_headers(a); watch_headers(b); watch_headers(different);
    jet_rt_handle_drop_jet_http_headers(a); value_is(&b->data[0].value,"first"); value_is(&b->data[1].value,""); value_is(&b->data[2].value,"caf\xc3\xa9"); value_is(&b->data[3].value,LONG_VALUE);
    assert(owners(&b->data[3].value)==1);
    jet_rt_handle_drop_jet_http_headers(b); jet_rt_handle_drop_jet_http_headers(different); jet_rt_handle_drop_jet_http_headers(NULL); all_freed();
    puts("http headers: ordered deep ownership + equality ok"); return 0;
}
