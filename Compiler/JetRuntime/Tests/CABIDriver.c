// Real runtime C-ABI client.
// Mirrors the retired native_backend_stop_and_euclid_exports contract and
// retains allocator process modes for RunAllocParity.jet.
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"
typedef struct { unsigned char *ptr; uint64_t len,cap; } TextCarrier;
typedef TextCarrier *Text;
_Static_assert(sizeof(TextCarrier)==24 && offsetof(TextCarrier,cap)==16,"canonical E4 Text24");
extern int32_t jet_rt_main(void (*)(void));
extern Text jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_drop(Text);
extern void *jet_rt_alloc(int64_t,int64_t);
extern void jet_rt_free(void *,int64_t,int64_t);
extern Text jet_rt_string_clone(Text);
extern const unsigned char *jet_rt_string_data(Text);
extern int64_t jet_rt_string_byte_len(Text);
extern int64_t jet_char_len(JetString *);
extern bool jet_string_is_empty(JetString *);
extern Text jet_rt_string_builder_new(void);
extern void jet_rt_string_builder_push_static(Text,const void *,int64_t);
extern void jet_rt_string_builder_push(Text,Text);
extern void jet_rt_int_to_string_into(JetString *,int64_t);
extern void jet_term_write_stdout_line(Text,bool);
extern void jet_rt_require_debug_string_into(JetString *,Text);
extern int64_t jet_int_div_euclid(int64_t,int64_t,const void *,int64_t,int64_t);
extern int64_t jet_int_rem_euclid(int64_t,int64_t,const void *,int64_t,int64_t);
extern void jet_rt_numeric_stop(const void *,int64_t,int64_t,const void *,int64_t);
extern void jet_rt_require_stop(int64_t,const uintptr_t *,Text,Text,Text,Text);
#ifndef C_ABI_ALLOC_ONLY
static const char file[]="main.jet", function[]="run", source[]="    #require_eq(total, 2)";
static Text text(const char *s) { return jet_rt_string_from_static(s,(int64_t)strlen(s)); }
static void print_owned(Text value) { jet_term_write_stdout_line(value,true); jet_rt_string_drop(value); }
static void require_stop(int64_t kind,Text message,Text left,Text right,Text locals) {
    // Lower/Require.jet's eleven-word immutable descriptor. Context words0/0.
    const uintptr_t words[]={ (uintptr_t)file,sizeof(file)-1,3,
        (uintptr_t)function,sizeof(function)-1,(uintptr_t)source,sizeof(source)-1,5,23,0,0 };
    _Static_assert(sizeof(words)==11*sizeof(uintptr_t),"require descriptor11");
    jet_rt_require_stop(kind,words,message,left,right,locals);
}
// An Int's text is a String value written into the caller's cell.
static void print_int(int64_t value) { JetString cell; jet_rt_int_to_string_into(&cell,value); print_owned((Text)(void *)&cell); }
static void values(void) {
    print_int(jet_int_div_euclid(-7,2,file,sizeof(file)-1,4));
    print_int(jet_int_rem_euclid(-7,2,file,sizeof(file)-1,4));
    Text raw=text("a\"b\n"); JetString quoted; jet_rt_require_debug_string_into(&quoted,raw); print_owned((Text)(void *)&quoted); jet_rt_string_drop(raw);
}
static void text_carriers(void) {
    static const unsigned char input[]={ 'h',0xc3,0xa9,0,0xf0,0x9f,0x98,0x80 };
    const uint64_t len=sizeof(input);
    // A heap text is [data,len,cap] with one owner; its clone is an independent copy.
    Text carrier=jet_rt_string_from_static(input,(int64_t)len); const unsigned char *ptr=carrier->ptr;
    assert(jet_rt_string_data(carrier)==ptr && jet_rt_string_byte_len(carrier)==(int64_t)len && jet_char_len(JET_STRING_ARG(carrier))==4);
    Text clone=jet_rt_string_clone(carrier); assert(clone!=carrier && clone->ptr!=ptr && !memcmp(clone->ptr,ptr,(size_t)len)); jet_rt_string_drop(carrier);
    assert(clone->len==len && !memcmp(clone->ptr,input,(size_t)len)); jet_rt_string_drop(clone);
    // A C caller's static handle (cap 0 over rodata) is immortal: its clone is itself and its drop frees nothing.
    static TextCarrier literal={ (unsigned char *)(uintptr_t)input, sizeof(input), 0 };
    assert(jet_rt_string_clone(&literal)==&literal); jet_rt_string_drop(&literal); jet_rt_string_drop(&literal);
    assert(literal.ptr==input && literal.len==len && literal.cap==0);
    Text empty=jet_rt_string_builder_new(); assert((uintptr_t)empty->ptr==1 && empty->len==0 && empty->cap==0 && jet_string_is_empty(JET_STRING_ARG(empty)));
    unsigned char seed[2*sizeof(input)]; memcpy(seed,input,(size_t)len); memcpy(seed+len,input,(size_t)len);
    jet_rt_string_builder_push_static(empty,seed,(int64_t)sizeof(seed));
    unsigned char *first=empty->ptr; jet_rt_string_builder_push(empty,empty);
    assert(empty->ptr!=first && empty->len==sizeof(seed)*2);
    const unsigned char *window=empty->ptr+len;
    jet_rt_string_builder_push_static(empty,window,(int64_t)len); // aliases + grows
    unsigned char *grown=empty->ptr; window=empty->ptr+len;
    jet_rt_string_builder_push_static(empty,window,(int64_t)len); // aliases without growth
    assert(empty->ptr==grown);
    window=empty->ptr; uint64_t count=empty->len;
    jet_rt_string_builder_push_static(empty,window,(int64_t)count); // aliases + grows
    // The builder is the finished text.
    assert(empty->len==12*len);
    for(uint64_t i=0;i<12;++i) assert(!memcmp(empty->ptr+i*len,input,(size_t)len));
    jet_rt_string_drop(empty); jet_rt_string_drop(NULL);
}
// Atomic counts: 8 threads retain and release one block concurrently; then
// 8 concurrent final releases see exactly one last owner.
extern void jet_rt_rc_retain(int64_t *); extern bool jet_rt_rc_release(int64_t *); extern bool jet_rt_rc_unique(int64_t *);
static int64_t shared_count;
static int last_owners;
static void *rc_churn(void *unused) {
    (void)unused;
    for(int i=0;i<100000;++i) { jet_rt_rc_retain(&shared_count); assert(!jet_rt_rc_release(&shared_count)); }
    jet_rt_rc_retain(&shared_count);
    return NULL;
}
static void *rc_last(void *unused) {
    (void)unused;
    if(jet_rt_rc_release(&shared_count)) __atomic_add_fetch(&last_owners,1,__ATOMIC_SEQ_CST);
    return NULL;
}
static void refcount_threads(void) {
    pthread_t threads[8];
    shared_count=1;
    for(int i=0;i<8;++i) assert(!pthread_create(&threads[i],NULL,rc_churn,NULL));
    for(int i=0;i<8;++i) assert(!pthread_join(threads[i],NULL));
    assert(shared_count==9 && !jet_rt_rc_unique(&shared_count));
    assert(!jet_rt_rc_release(&shared_count) && shared_count==8);
    for(int i=0;i<8;++i) assert(!pthread_create(&threads[i],NULL,rc_last,NULL));
    for(int i=0;i<8;++i) assert(!pthread_join(threads[i],NULL));
    assert(last_owners==1 && shared_count==0);
    int64_t immortal=INT64_MIN; jet_rt_rc_retain(&immortal); assert(!jet_rt_rc_release(&immortal) && immortal==INT64_MIN && !jet_rt_rc_unique(&immortal));
    puts("refcount ok");
}
// Ordinary heap blocks carry a 16-byte header (no reference count word):
// every heap allocation has a non-zero header word at `payload - 8`, is
// unique, and releases cleanly; a static box has a 16-byte zero header so
// retain is a no-op and unique/release return false.
extern void jet_rt_block_retain(void *); extern bool jet_rt_block_release(void *); extern bool jet_rt_block_unique(void *);
static const int64_t block_sizes[]={8,24,40,104,232,488,1000,2024,4000,70000};
static int64_t shared_size;
static void *block_churn(void *unused) {
    (void)unused;
    for(int i=0;i<64;++i) {
        void *own=jet_rt_alloc(shared_size,8);
        assert(((const int64_t *)own)[-1]!=0 && jet_rt_block_unique(own));
        memset(own,0xA5,(size_t)shared_size);
        assert(jet_rt_block_unique(own));
        assert(jet_rt_block_release(own));
        jet_rt_free(own,shared_size,8);
    }
    return NULL;
}
static void block_threads(void) {
    for(size_t s=0;s<sizeof(block_sizes)/sizeof(block_sizes[0]);++s) {
        pthread_t threads[8];
        shared_size=block_sizes[s];
        void *main_block=jet_rt_alloc(shared_size,8);
        assert(((const int64_t *)main_block)[-1]!=0 && jet_rt_block_unique(main_block));
        memset(main_block,0x5A,(size_t)shared_size);
        for(int i=0;i<8;++i) assert(!pthread_create(&threads[i],NULL,block_churn,NULL));
        for(int i=0;i<8;++i) assert(!pthread_join(threads[i],NULL));
        for(int64_t at=0;at<shared_size;++at) assert(((const unsigned char *)main_block)[at]==0x5A);
        assert(jet_rt_block_release(main_block));
        jet_rt_free(main_block,shared_size,8);
    }
    puts("blocks ok");
}
static void *box_churn(void *unused) {
    (void)unused;
    for(int i=0;i<256;++i) {
        void *nested=jet_rt_alloc(16,8); ((int64_t *)nested)[0]=1; ((int64_t *)nested)[1]=42;
        void *outer=jet_rt_alloc(8,8); ((void **)outer)[0]=nested;
        assert(jet_rt_block_unique(outer) && jet_rt_block_unique(nested));
        assert(jet_rt_block_release(outer));
        assert(((const int64_t *)nested)[1]==42);
        assert(jet_rt_block_release(nested));
        jet_rt_free(nested,16,8);
        jet_rt_free(outer,8,8);
    }
    return NULL;
}
static void box_threads(void) {
    pthread_t threads[8];
    for(int i=0;i<8;++i) assert(!pthread_create(&threads[i],NULL,box_churn,NULL));
    for(int i=0;i<8;++i) assert(!pthread_join(threads[i],NULL));
    static int64_t frozen[4]={0,0,42,0};
    void *immortal=&frozen[2];
    jet_rt_block_retain(immortal); assert(!jet_rt_block_release(immortal) && !jet_rt_block_unique(immortal) && frozen[0]==0 && frozen[1]==0);
    puts("boxes ok");
}
static void euclid_by_zero(void) { (void)jet_int_rem_euclid(1,0,file,sizeof(file)-1,6); }
static void numeric_stop(void) {
    static const char message[]="This addition overflows the value's type (the result is outside its range)";
    jet_rt_numeric_stop(file,sizeof(file)-1,7,message,sizeof(message)-1);
}
static void require(void) { require_stop(0,text("condition failed"),NULL,NULL,text("total = 1")); }
static void require_eq(void) { require_stop(1,NULL,text("1"),text("2"),NULL); }
static void panic_case(void) { require_stop(2,text("boom"),NULL,NULL,NULL); }
#endif
static void alloc_invalid_layout(void) { (void)jet_rt_alloc(1,3); }
static void alloc_failure(void) { (void)jet_rt_alloc(INT64_MAX-7,8); }
// Checked-mode cases (Alloc.jet checked mode, on in every C host that links
// the runtime object): each bad free traps naming this function;
// checked-clean exercises good layouts end to end.
static void alloc_checked_clean(void) {
    static const int64_t aligns[]={1,8,16,64,4096};
    for(int a=0;a<5;++a) for(int64_t size=0;size<=9000;size=size*3+1) {
        unsigned char *p=jet_rt_alloc(size,aligns[a]);
        assert(p && !((uintptr_t)p&(uintptr_t)(aligns[a]-1)));
        memset(p,0x5a,(size_t)size);
        jet_rt_free(p,size,aligns[a]);
    }
}
static void alloc_double_free(void) {
    void *p=jet_rt_alloc(40,8);
    jet_rt_free(p,40,8);
    jet_rt_free(p,40,8);
}
static void alloc_foreign_free(void) {
    static int64_t words[8];
    jet_rt_free(&words[4],16,8);
}
static void alloc_layout_mismatch(void) {
    void *p=jet_rt_alloc(24,8);
    jet_rt_free(p,16,8);
}
static void alloc_overflow(void) {
    unsigned char *p=jet_rt_alloc(20,1);
    memset(p,1,21);
    jet_rt_free(p,20,1);
}
static void alloc_write_after_free(void) {
    unsigned char *p=jet_rt_alloc(40,8);
    jet_rt_free(p,40,8);
    p[3]=1;
}
extern void jet_rt_host_arguments(int64_t,char **,char **);
extern char **environ;
int main(int argc,char **argv) {
    // Startup env/argv capture precedes any runtime entry (HostStartup.jet).
    jet_rt_host_arguments(argc,argv,environ);
    void (*entry)(void)=NULL;
    if(argc==2) {
#ifndef C_ABI_ALLOC_ONLY
        if(!strcmp(argv[1],"values")) entry=values;
        else if(!strcmp(argv[1],"text-carriers")) entry=text_carriers;
        else if(!strcmp(argv[1],"refcount-threads")) entry=refcount_threads;
        else if(!strcmp(argv[1],"block-threads")) entry=block_threads;
        else if(!strcmp(argv[1],"box-threads")) entry=box_threads;
        else if(!strcmp(argv[1],"euclid-by-zero")) entry=euclid_by_zero;
        else if(!strcmp(argv[1],"numeric-stop")) entry=numeric_stop;
        else if(!strcmp(argv[1],"require")) entry=require;
        else if(!strcmp(argv[1],"require-eq")) entry=require_eq;
        else if(!strcmp(argv[1],"panic")) entry=panic_case;
#endif
        if(!strcmp(argv[1],"alloc-invalid-layout")) entry=alloc_invalid_layout;
        else if(!strcmp(argv[1],"alloc-failure")) entry=alloc_failure;
        else if(!strcmp(argv[1],"alloc-checked-clean")) entry=alloc_checked_clean;
        else if(!strcmp(argv[1],"alloc-double-free")) entry=alloc_double_free;
        else if(!strcmp(argv[1],"alloc-foreign-free")) entry=alloc_foreign_free;
        else if(!strcmp(argv[1],"alloc-layout-mismatch")) entry=alloc_layout_mismatch;
        else if(!strcmp(argv[1],"alloc-overflow")) entry=alloc_overflow;
        else if(!strcmp(argv[1],"alloc-write-after-free")) entry=alloc_write_after_free;
    }
    if(!entry) { fputs("unknown C ABI case\n",stderr); return 2; }
    return jet_rt_main(entry);
}
