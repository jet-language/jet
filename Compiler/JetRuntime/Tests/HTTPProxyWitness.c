// Link real Jet object. No provider mocks.
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "JetStringValue.h"
typedef struct { unsigned char *data; int64_t length,capacity; } Text;
typedef struct { int64_t ordinal; JetString payload; } Proxy;
_Static_assert(sizeof(Proxy)==32 && offsetof(Proxy,payload)==8,"HTTP Proxy32");
extern void jet_rt_alloc_init(void);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Text *jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_drop(Text *);
extern Proxy *jet_rt_record_new_jet_http_proxy_from_environment(void);
extern Proxy *jet_rt_record_new_jet_http_proxy_none(void);
extern Proxy *jet_rt_record_new_jet_http_proxy_url(const JetString *);
extern int64_t jet_rt_record_tag_jet_http_proxy(Proxy *);
JET_STRING_INTO(jet_rt_record_get_jet_http_proxy_url,Proxy *)
extern Proxy *jet_rt_handle_clone_jet_http_proxy(Proxy *);
extern void jet_rt_handle_drop_jet_http_proxy(Proxy *);
static struct { void *p; int64_t n,a; unsigned freed; } watched[20];
static size_t count;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *p,int64_t n,int64_t a) {
    for(size_t i=0;i<count;i++) if(watched[i].p==p) assert(n==watched[i].n && a==watched[i].a && ++watched[i].freed==1);
}
static void watch(void *p,int64_t n,int64_t a) {
    assert(p && count<20); watched[count].p=p; watched[count].n=n; watched[count].a=a; watched[count++].freed=0;
}
static void watch_text(Text *t) { watch((char *)(t)-8,104,8); if((const char *)t->data!=(const char *)t+32) watch(t->data,t->capacity,1); }
// Heap text is [count][data,len,cap,cache]; the owner count is the word before.
static int64_t owners(Text *t) { return *(int64_t *)((char *)t-8)&INT64_C(0x3fffffffffffffff); }
static void watch_proxy(Proxy *p) { watch(p,32,8); if(p->ordinal==2) jet_string_watch_blocks(&p->payload,watch); }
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
static void url(const char *s) {
    Text *source=text(s); JetString lent=jet_string_of_handle(source);
    Proxy *p=jet_rt_record_new_jet_http_proxy_url(&lent),*copy=jet_rt_handle_clone_jet_http_proxy(p);
    JetString getter=jet_rt_record_get_jet_http_proxy_url(p);
    assert(jet_rt_record_tag_jet_http_proxy(p)==2 && p!=copy);
    // Constructor, clone and getter each take one more owner of a long
    // text; a short one is inline in each.
    value_is(&p->payload,source,s); value_is(&copy->payload,source,s); value_is(&getter,source,s);
    if(strlen(s)>40) assert(owners(source)==4);
    watch_text(source); watch_proxy(p); watch_proxy(copy); jet_string_watch_blocks(&getter,watch);
    jet_rt_string_drop(source); jet_rt_handle_drop_jet_http_proxy(p);
    if(strlen(s)>40) assert(owners(source)==2);
    value_is(&copy->payload,source,s); value_is(&getter,source,s);
    jet_rt_handle_drop_jet_http_proxy(copy); jet_rt_string_drop((Text *)(void *)&getter); all_freed();
}
static void wrong_getter(int64_t ordinal) {
    int fd[2]; assert(pipe(fd)==0); pid_t pid=fork(); assert(pid>=0);
    if(!pid) {
        close(fd[0]); assert(dup2(fd[1],STDERR_FILENO)>=0); close(fd[1]);
        Proxy wrong={ordinal,{0,0,0}}; JetString out; jet_rt_record_get_jet_http_proxy_url_into(&out,&wrong); _exit(99);
    }
    close(fd[1]); char out[1024]; size_t used=0; ssize_t n;
    while((n=read(fd[0],out+used,sizeof(out)-1-used))>0) { used+=(size_t)n; assert(used<sizeof(out)-1); }
    close(fd[0]); out[used]=0; int status; assert(waitpid(pid,&status,0)==pid);
    assert(WIFEXITED(status) && WEXITSTATUS(status)==70 && strstr(out,"record variant index out of range") && strstr(out,"<core.prelude>"));
}
int main(void) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    Proxy *environment=jet_rt_record_new_jet_http_proxy_from_environment(),*none=jet_rt_record_new_jet_http_proxy_none();
    Proxy *a=jet_rt_handle_clone_jet_http_proxy(environment),*b=jet_rt_handle_clone_jet_http_proxy(none);
    assert(jet_rt_record_tag_jet_http_proxy(environment)==0 && jet_rt_record_tag_jet_http_proxy(none)==1 && a!=environment && b!=none);
    assert(a->ordinal==0 && b->ordinal==1);
    watch_proxy(environment); watch_proxy(none); watch_proxy(a); watch_proxy(b);
    jet_rt_handle_drop_jet_http_proxy(environment); jet_rt_handle_drop_jet_http_proxy(none); jet_rt_handle_drop_jet_http_proxy(a); jet_rt_handle_drop_jet_http_proxy(b); all_freed();
    url("http://proxy.example:8080"); url("http://proxy.internal.example.com:8080/a/longer/path"); url(""); jet_rt_handle_drop_jet_http_proxy(NULL);
    wrong_getter(0); wrong_getter(1); wrong_getter(-1); wrong_getter(3);
    puts("http proxy: three variants + deep ownership + getter stops ok"); return 0;
}
