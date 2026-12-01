/* Real composed Jet native exports only.
 * Denied mode must take the registered E0712 stop (`Stop:
 * Jet.EffectWithoutAuthority`) at exit 70.
 * Workspace is called directly here; IR reachability is separately regen-owed. */
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "JetStringValue.h"

typedef struct { unsigned char *data; int64_t len,cap; } Text;
typedef struct { int64_t len,cap; JetString *data; } Authority;
_Static_assert(sizeof(Authority)==24 && offsetof(Authority,data)==16,"Authority24");
extern void jet_rt_alloc_init(void);
extern Text *jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_drop(Text *);
extern Authority *jet_authority_from_rights(const JetString *,int64_t);
extern Authority *jet_authority_workspace(void);
extern Authority *jet_authority_with(Authority *,const JetString *);
extern Authority *jet_authority_without(Authority *,const JetString *);
extern Authority *jet_rt_handle_clone_jet_authority(Authority *);
extern void jet_rt_handle_drop_jet_authority(Authority *);
extern bool jet_rt_handle_eq_jet_authority(Authority *,Authority *);
extern int64_t jet_rt_alloc_check_observe(int64_t, int64_t);
struct Watched { void *ptr; int64_t size,align; unsigned freed; };
static struct Watched watched[8192];
static size_t count;
static unsigned interceptions;
// A block watched again while still live is a shared owner of the same
// allocation (a refcounted text), so it stays one entry that must be freed once.
static void watch(void *ptr,int64_t size,int64_t align) {
    assert(ptr && count<sizeof(watched)/sizeof(watched[0]));
    for(size_t i=0;i<count;++i) if(watched[i].ptr==ptr && !watched[i].freed) {
        assert(size==watched[i].size && align==watched[i].align);
        return;
    }
    watched[count++]=(struct Watched){ptr,size,align,0};
}
// Heap text is [count][data,len,cap,cache]: the owner count sits in the word
// before the header.
static int64_t owners(Text *t) { return *(int64_t *)((char *)t-8)&INT64_C(0x3fffffffffffffff); }
// The checked heap reports every free it accepts here, the runtime's own
// included (jet_rt_alloc_check_observe), before it reclaims the block.
static void observe_free(void *ptr,int64_t size,int64_t align) {
    ++interceptions;
    for(size_t i=count;i>0;--i) if(watched[i-1].ptr==ptr && !watched[i-1].freed) {
        assert(size==watched[i-1].size && align==watched[i-1].align);
        watched[i-1].freed=1;
        break;
    }
}
static Text *heap(const char *s) { return jet_rt_string_from_static(s,(int64_t)strlen(s)); }
static bool same_text(const JetString *a,const JetString *b) {
    int64_t len=jet_string_len(a);
    return len==jet_string_len(b) && (len==0 || memcmp(jet_string_data(a),jet_string_data(b),(size_t)len)==0);
}
static bool text_is(const JetString *a,Text *b) {
    return jet_string_len(a)==b->len && (b->len==0 || memcmp(jet_string_data(a),b->data,(size_t)b->len)==0);
}
static int compare(const JetString *a,const JetString *b) {
    int64_t al=jet_string_len(a),bl=jet_string_len(b),n=al<bl?al:bl;
    int c=n?memcmp(jet_string_data(a),jet_string_data(b),(size_t)n):0;
    return c?c:(al>bl)-(al<bl);
}
// Every right here is shorter than a String value, so each slot holds its
// text inline and owns no block of its own.
static void authority_watch(Authority *value) {
    assert(value && value->len>=0 && value->cap>=value->len);
    watch(value,24,8);
    if(value->cap) watch(value->data,value->cap*24,8);
    for(int64_t i=0;i<value->len;++i) {
        assert(jet_string_is_inline(&value->data[i]));
        if(i) assert(compare(&value->data[i-1],&value->data[i])<0);
    }
}
// The rights a program hands over are a List of String values; the
// authority keeps values of its own.
static Authority *from(Text *const *slots,int64_t length) {
    JetString values[8];
    if(slots) {
        assert(length<=8);
        for(int64_t i=0;i<length;++i) values[i]=jet_string_of_handle(slots[i]);
    }
    Authority *value=jet_authority_from_rights(slots?values:NULL,length);
    authority_watch(value);
    return value;
}
// Equal rights in two separate lists: neither list's slots alias the other's.
static void independent(Authority *a,Authority *b) {
    assert(a!=b && a->len==b->len && jet_rt_handle_eq_jet_authority(a,b));
    if(a->len) assert(a->data!=b->data);
    for(int64_t i=0;i<a->len;++i) assert(same_text(&a->data[i],&b->data[i]));
}
// A short right handed over is copied into the list, so the caller's text
// keeps its one owner.
static void narrow(Authority *held,const char *requested) {
    Text *text=heap(requested);
    Text *slots[]={text};
    JetString value_text=jet_string_of_handle(text);
    Authority *value=jet_authority_with(held,&value_text);
    authority_watch(value);
    assert(value->len==1 && text_is(&value->data[0],text) && owners(text)==1);
    Authority *expected=from(slots,1);
    independent(value,expected);
    assert(owners(text)==1);
    jet_rt_handle_drop_jet_authority(value);
    jet_rt_handle_drop_jet_authority(expected);
    assert(owners(text)==1);
    jet_rt_string_drop(text);
}
int main(int argc,char **argv) {
    assert(jet_rt_alloc_check_observe(0, (int64_t)(uintptr_t)observe_free) == 1);
    jet_rt_alloc_init();
    // Rights a list of String values hands over are the runtime's own copies
    // (each is short); the probes it only reads stay borrowed.
    Text *fs=heap("FS"),*net=heap("Net.Read"),*fsread=heap("FS.Read(\"repo\")"),*empty=heap("");
    unsigned char nul_bytes[]={'N',0,'x'};
    Text *nul=jet_rt_string_from_static(nul_bytes,3),*unicode=heap("\xe2\x98\x83");
    JetString near=jet_string_static("FSX");
    JetString fs_value=jet_string_of_handle(fs);
    Text *slots[]={net,fs,fsread,fs,unicode,nul,empty,net};
    Authority *held=from(slots,8);
    assert(held->len==6 && slots[0]==net && slots[3]==fs && nul_bytes[1]==0);
    assert(owners(net)==1 && owners(fs)==1 && owners(nul)==1);
    if(argc>1) {
        assert(argc==2 && strcmp(argv[1],"denied")==0);
        (void)jet_authority_with(held,&near);
        assert(!"denied authority returned instead of stopping");
    }
    Text *reverse[]={net,empty,nul,unicode,fs,fsread};
    Authority *permuted=from(reverse,6);
    independent(held,permuted);
    Authority *clone=jet_rt_handle_clone_jet_authority(held);
    authority_watch(clone);
    independent(held,clone);
    nul_bytes[2]='y';
    assert(jet_string_len(&clone->data[3])==3 && jet_string_data(&clone->data[3])[2]=='x');
    nul_bytes[2]='x';
    jet_rt_handle_drop_jet_authority(held);
    assert(jet_rt_handle_eq_jet_authority(clone,permuted));
    Text *other_net=heap("Net.Write");
    Text *changed_slots[]={other_net,empty,nul,unicode,fs,fsread};
    Authority *changed=from(changed_slots,6);
    assert(changed->len==clone->len && !jet_rt_handle_eq_jet_authority(changed,clone));
    narrow(clone,"FS");
    narrow(clone,"FS.Read");
    narrow(clone,"FS(\"repo\")");
    narrow(clone,"FS.Read(\"repo/src\")");
    narrow(clone,"Net.Read");
    narrow(clone,"Net.Read(\"api\")");
    narrow(clone,"");
    Authority *without=jet_authority_without(clone,&fs_value);
    authority_watch(without);
    Text *remaining[]={empty,nul,net,unicode};
    Authority *expected=from(remaining,4);
    independent(without,expected);
    assert(!jet_rt_handle_eq_jet_authority(clone,without));
    Authority *unchanged=jet_authority_without(clone,&near);
    authority_watch(unchanged);
    independent(unchanged,clone);
    JetString prefix=jet_string_static("FS.Read(\"repo\")");
    Authority *exact=jet_authority_without(clone,&prefix);
    authority_watch(exact);
    assert(exact->len==5);
    Text *dot=heap(".");
    JetString dot_value=jet_string_of_handle(dot);
    Authority *dot_rights=jet_authority_with(clone,&dot_value);
    authority_watch(dot_rights);
    assert(dot_rights->len==1 && text_is(&dot_rights->data[0],dot) && owners(dot)==1);
    Authority *none=from(NULL,99),*negative=from(slots,-1),*zero=from(slots,0);
    assert(none->len==0 && negative->len==0 && zero->len==0);
    assert(jet_rt_handle_eq_jet_authority(none,negative) && jet_rt_handle_eq_jet_authority(none,zero));
    Authority *empty_clone=jet_rt_handle_clone_jet_authority(none);
    authority_watch(empty_clone);
    assert(empty_clone!=none && empty_clone->len==0 && jet_rt_handle_eq_jet_authority(empty_clone,none));
    Authority *workspace=jet_authority_workspace();
    authority_watch(workspace);
    Text *workspace_read=heap("FS.Read(\"repo\")"),*workspace_write=heap("FS.Write(\".jet/build\")");
    Text *workspace_slots[]={workspace_write,workspace_read};
    Authority *workspace_expected=from(workspace_slots,2);
    independent(workspace,workspace_expected);
    jet_rt_handle_drop_jet_authority(NULL);
    Authority *lists[]={clone,permuted,changed,without,expected,unchanged,exact,dot_rights,none,negative,zero,empty_clone,workspace,workspace_expected};
    for(size_t i=0;i<sizeof(lists)/sizeof(lists[0]);++i) jet_rt_handle_drop_jet_authority(lists[i]);
    // Each right was only ever held by its C owner; that last release frees it.
    Text *texts[]={fs,net,fsread,empty,nul,unicode,other_net,dot,workspace_read,workspace_write};
    for(size_t i=0;i<sizeof(texts)/sizeof(texts[0]);++i) { assert(owners(texts[i])==1); jet_rt_string_drop(texts[i]); }
    assert(interceptions>0);
    for(size_t i=0;i<count;++i) assert(watched[i].freed==1);
    puts("Authority ownership/set/attenuation/workspace OK");
    return 0;
}
