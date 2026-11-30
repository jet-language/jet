// Real Jet-object client; no provider mocks.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
#include <unistd.h>
#include <sys/wait.h>
typedef struct { unsigned char *data; int64_t length, capacity, cache; } Text;
typedef struct { int64_t word; } Word;
_Static_assert(sizeof(Text)==32 && offsetof(Text,capacity)==16,"refcounted text body32 behind its owner word");
_Static_assert(sizeof(Word)==8,"EncodingABI word8");
extern void jet_rt_alloc_init(void);
extern void *jet_rt_alloc(int64_t,int64_t);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
extern Text *jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_drop(Text *);
#define DECLARE_TEXT(T) \
extern Text *jet_rt_handle_clone_##T(Text *); \
extern void jet_rt_handle_drop_##T(Text *); \
extern bool jet_rt_handle_eq_##T(Text *,Text *); \
JET_STRING_INTO(jet_rt_handle_show_##T,Text *)
DECLARE_TEXT(jet_http_method)
DECLARE_TEXT(jet_http_header_name)
DECLARE_TEXT(jet_http_header_value)
#define DECLARE_WORD(T) \
extern Word *jet_rt_handle_clone_##T(Word *); \
extern void jet_rt_handle_drop_##T(Word *); \
extern bool jet_rt_handle_eq_##T(Word *,Word *); \
JET_STRING_INTO(jet_rt_handle_show_##T,Word *)
DECLARE_WORD(jet_http_status)
DECLARE_WORD(jet_http_version)
static struct { void *p; int64_t n,a; unsigned freed; } watched[16];
static size_t count;
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *p,int64_t n,int64_t a) {
    for(size_t i=0;i<count;i++) if(watched[i].p==p) {
        assert(n==watched[i].n && a==watched[i].a);
        assert(++watched[i].freed==1);
    }
}
static void watch(void *p,int64_t n,int64_t a) {
    assert(p && count<16);
    watched[count].p=p; watched[count].n=n; watched[count].a=a;
    watched[count++].freed=0;
}
static void watch_text(Text *t) { watch((char *)(t)-8,104,8); if((const char *)t->data!=(const char *)t+32) watch(t->data,t->capacity,1); }
static void all_freed(void) { for(size_t i=0;i<count;i++) assert(watched[i].freed==1); count=0; }
static void none_freed(void) { for(size_t i=0;i<count;i++) assert(watched[i].freed==0); }
static int64_t owners(Text *t) { return *(int64_t *)((char *)t-8) & 0x3fffffffffffffff; }
static Text *text(const char *s) { return jet_rt_string_from_static(s,(int64_t)strlen(s)); }
static void text_is(Text *t,const char *s) { assert(t->length==(int64_t)strlen(s)); assert(!memcmp(t->data,s,(size_t)t->length)); }
static void value_is(const JetString *v,const char *s) { assert(jet_string_len(v)==(int64_t)strlen(s)); assert(!memcmp(jet_string_data(v),s,strlen(s))); }
// Text handles share one refcounted block: clone retains the same text, and
// show renders a String value: inline when short, else one more owner of it.
static void text_case(const char *s,Text *(*clone)(Text *),void (*drop)(Text *),bool (*eq)(Text *,Text *),JetString (*show)(Text *)) {
    Text *a=text(s),*b=clone(a),*d=text("different"); JetString c=show(a);
    bool shared=strlen(s)>JET_STRING_INLINE_MAX;
    assert(a==b && owners(a)==(shared ? 3 : 2) && owners(d)==1); text_is(a,s); value_is(&c,s);
    if(shared) assert(jet_string_is_owned(&c) && jet_string_owner(&c)==(uint64_t)(uintptr_t)a); else assert(jet_string_is_inline(&c));
    assert(eq(a,b) && eq(b,a) && !eq(a,d) && !eq(d,a));
    watch_text(a); watch_text(d);
    drop(a); assert(owners(b)==(shared ? 2 : 1)); text_is(b,s); drop(b);
    if(shared) { assert(owners(a)==1); none_freed(); }
    value_is(&c,s); jet_rt_string_drop((Text *)(void *)&c); drop(d); drop(NULL); all_freed();
}
static void word_case(int64_t n,const char *s,Word *(*clone)(Word *),void (*drop)(Word *),bool (*eq)(Word *,Word *),JetString (*show)(Word *)) {
    Word *a=jet_rt_alloc(8,8); a->word=n;
    Word *b=clone(a),different={n+1};
    assert(a!=b && b->word==n && eq(a,b) && eq(b,a) && !eq(a,&different));
    JetString render=show(a); value_is(&render,s);
    watch(a,8,8); watch(b,8,8); jet_string_watch_blocks(&render,watch);
    drop(a); assert(b->word==n); drop(b); jet_rt_string_drop((Text *)(void *)&render); drop(NULL); all_freed();
}
static void invalid_version(void) {
    int fd[2]; assert(pipe(fd)==0); pid_t pid=fork(); assert(pid>=0);
    if(!pid) {
        close(fd[0]); assert(dup2(fd[1],STDERR_FILENO)>=0); close(fd[1]);
        Word invalid={3}; (void)jet_rt_handle_show_jet_http_version(&invalid); _exit(99);
    }
    close(fd[1]); char output[256]; size_t used=0; ssize_t n;
    while((n=read(fd[0],output+used,sizeof(output)-1-used))>0) { used+=(size_t)n; assert(used<sizeof(output)-1); }
    close(fd[0]); output[used]=0; int status; assert(waitpid(pid,&status,0)==pid);
    assert(WIFEXITED(status) && WEXITSTATUS(status)==101);
    assert(strstr(output,"unreachable")!=NULL);
}
#define TEXT_CASE(T,S) text_case(S,jet_rt_handle_clone_##T,jet_rt_handle_drop_##T,jet_rt_handle_eq_##T,jet_rt_handle_show_##T)
#define WORD_CASE(T,N,S) word_case(N,S,jet_rt_handle_clone_##T,jet_rt_handle_drop_##T,jet_rt_handle_eq_##T,jet_rt_handle_show_##T)
int main(void) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    TEXT_CASE(jet_http_method,"GET"); TEXT_CASE(jet_http_method,"PURGE");
    TEXT_CASE(jet_http_header_name,"X-Mixed-Case");
    TEXT_CASE(jet_http_header_value,""); TEXT_CASE(jet_http_header_value,"caf\xc3\xa9\tvalue"); TEXT_CASE(jet_http_header_value,"a header value long enough to share");
    WORD_CASE(jet_http_status,100,"100"); WORD_CASE(jet_http_status,599,"599");
    WORD_CASE(jet_http_version,0,"HTTP/1.0"); WORD_CASE(jet_http_version,1,"HTTP/1.1"); WORD_CASE(jet_http_version,2,"HTTP/2");
    invalid_version();
    puts("http primitives: clone/drop/eq/show + invalid tag ok");
    return 0;
}
