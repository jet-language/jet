// Native callback transport for the exact seed provider contract. NO crypto
// implementation: scripted steps enter the same private Rand adapter as live.
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
extern void jet_rt_alloc_init(void);
extern void jet_rt_thread_init(void);
extern void jet_rt_thread_attach(void);
extern void jet_rt_thread_detach(void);
extern void jet_rt_crypto_entropy_init(void);
extern void jet_rt_entropy_fixture_set(int64_t,int64_t);
extern void jet_rt_entropy_fixture_clear(void);
extern int64_t jet_rt_entropy_fixture_fill(void *,int64_t);
typedef struct { unsigned calls; int mode; unsigned char *base; unsigned zeroed; } Script;
static int all_zero(const unsigned char *p,int64_t n){for(int64_t i=0;i<n;++i)if(p[i])return 0;return 1;}
static int64_t step(int64_t raw,int64_t address,int64_t count) {
    Script *s=(Script *)(uintptr_t)raw;unsigned char *out=(unsigned char *)(uintptr_t)address;
    ++s->calls;
    if(all_zero(out,count))++s->zeroed;
    if(s->mode==0) {
        if(s->calls==1){assert(out==s->base&&count==7&&all_zero(out,7));out[0]=1;out[1]=2;return 2;}
        if(s->calls==2){assert(out==s->base+2&&count==5);memset(out,0xa5,5);return -4;}
        assert(s->calls==3&&out==s->base+2&&count==5);for(int i=0;i<5;++i){assert(out[i]==0);out[i]=(unsigned char)(i+3);}return 5;
    }
    if(s->mode==1||s->mode==2||s->mode==3){assert(count==32);memset(out,0x5a,8);return s->mode==1?0:(s->mode==2?-5:33);}
    if(s->mode==4){if(s->calls==1){assert(count==16);out[0]=1;out[1]=2;out[2]=3;out[3]=4;return 4;}assert(count==12);return -5;}
    // A provider that fills all or nothing (WASI random_get): every attempt
    // sees the whole span, zeroed; 16 interrupts, then the 17th call fills.
    if(s->mode==6){assert(out==s->base&&count==16);if(s->calls<17){memset(out,0xa5,16);return -4;}for(int i=0;i<16;++i)out[i]=(unsigned char)(i+1);return 16;}
    // Interrupted forever: the 17th interrupt in a row is final.
    if(s->mode==7){assert(out==s->base&&count==16&&s->calls<=17);memset(out,0xa5,16);return -4;}
    // Progress resets the run: one byte, then an interrupt, 19 times over.
    if(s->mode==8){assert(count==20-(int64_t)(s->calls/2));if(s->calls%2==0){memset(out,0xa5,(size_t)count);return -4;}out[0]=(unsigned char)(s->calls/2+1);return 1;}
    assert(s->mode==5);memset(out,0xa5,(size_t)count);return -38;
}
static void set(Script *s){jet_rt_entropy_fixture_set((int64_t)(uintptr_t)step,(int64_t)(uintptr_t)s);}
static void zero(const unsigned char *p,size_t n){for(size_t i=0;i<n;++i)assert(p[i]==0);}
static unsigned char live[8][64];
static void *worker(void *arg){uintptr_t i=(uintptr_t)arg;jet_rt_thread_attach();assert(jet_rt_entropy_fixture_fill(live[i],64)==0);jet_rt_thread_detach();return NULL;}
int main(void){
    jet_rt_alloc_init();jet_rt_thread_init();jet_rt_crypto_entropy_init();
    unsigned char guarded[34];memset(guarded,0xa5,sizeof guarded);guarded[0]=0x42;guarded[33]=0x24;
    Script script={0,0,guarded+1,0};set(&script);assert(jet_rt_entropy_fixture_fill(guarded+1,7)==0);assert(script.calls==3);assert(memcmp(guarded+1,"\x01\x02\x03\x04\x05\x06\x07",7)==0);puts("suffix ok=0 calls=3 bytes=01020304050607");
    for(int mode=1;mode<=3;++mode){memset(guarded+1,0xa5,32);script=(Script){0,mode,guarded+1,0};set(&script);assert(jet_rt_entropy_fixture_fill(guarded+1,32)==1);zero(guarded+1,32);assert(guarded[0]==0x42&&guarded[33]==0x24);}puts("failure zero oversized ok=1 wipe=32");
    memset(guarded+1,0xa5,16);script=(Script){0,4,guarded+1,0};set(&script);assert(jet_rt_entropy_fixture_fill(guarded+1,16)==1);assert(script.calls==2);zero(guarded+1,16);puts("partial ok=1 wipe=16");
    memset(guarded+1,0xa5,16);script=(Script){0,5,guarded+1,0};set(&script);assert(jet_rt_entropy_fixture_fill(guarded+1,16)==1);zero(guarded+1,16);puts("unsupported ok=1 wipe=16");
    memset(guarded+1,0xa5,16);script=(Script){0,6,guarded+1,0};set(&script);assert(jet_rt_entropy_fixture_fill(guarded+1,16)==0);assert(script.calls==17&&script.zeroed==17);assert(memcmp(guarded+1,"\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0a\x0b\x0c\x0d\x0e\x0f\x10",16)==0);puts("interrupt whole ok=0 calls=17 zeroed=17 bytes=0102030405060708090a0b0c0d0e0f10");
    memset(guarded+1,0xa5,16);script=(Script){0,7,guarded+1,0};set(&script);assert(jet_rt_entropy_fixture_fill(guarded+1,16)==1);assert(script.calls==17&&script.zeroed==17);zero(guarded+1,16);assert(guarded[0]==0x42);puts("interrupt cap ok=1 calls=17 zeroed=17 wipe=16");
    memset(guarded+1,0xa5,20);script=(Script){0,8,guarded+1,0};set(&script);assert(jet_rt_entropy_fixture_fill(guarded+1,20)==0);assert(script.calls==39);for(int i=0;i<20;++i)assert(guarded[1+i]==(unsigned char)(i+1));puts("interrupt progress ok=0 calls=39 interrupts=19");
    unsigned before=script.calls;assert(jet_rt_entropy_fixture_fill(NULL,0)==0);assert(jet_rt_entropy_fixture_fill(NULL,-1)==1);assert(jet_rt_entropy_fixture_fill(NULL,1048577)==1);assert(script.calls==before);
    // Child threads must not inherit the parent's deliberately failing hook.
    pthread_t threads[8];for(uintptr_t i=0;i<8;++i)assert(pthread_create(&threads[i],NULL,worker,(void *)i)==0);for(size_t i=0;i<8;++i)assert(pthread_join(threads[i],NULL)==0);
    for(size_t i=0;i<8;++i){unsigned aggregate=0;for(size_t k=0;k<64;++k)aggregate|=live[i][k];assert(aggregate);for(size_t j=0;j<i;++j)assert(memcmp(live[i],live[j],64)!=0);}
    jet_rt_entropy_fixture_clear();jet_rt_entropy_fixture_clear();assert(jet_rt_entropy_fixture_fill(guarded+1,32)==0);
    jet_rt_thread_detach();return 0;
}
