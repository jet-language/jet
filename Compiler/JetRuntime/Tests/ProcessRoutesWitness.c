// Canonical raw adapter and logical-environment ABI witness; real kernel fds.
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "JetStringValue.h"
typedef struct { unsigned char *data; int64_t len,capacity; } Text;
typedef struct { int64_t len,capacity; void *data; } List;
typedef struct { void *owner; int64_t child,as_cwd; } Directory;
// The cwd and the policy wire are String values in place at the record's
// tail; their words hold that value's address when set and NULL when not.
typedef struct { List *cmd; JetString *cwd; int64_t clear; List *set,*remove; int64_t *in,out,err,*timeout,*output,*cpu,*memory,*files,detached; void *terminal; JetString *wire; List *directories; int64_t parent_death; List *cpu_affinity; int64_t io_class,io_level,memory_scope,memory_scope_bytes,keep_refusal; JetString cwd_text,wire_text; int64_t isolate; List *binds; int64_t memory_scope_high,memory_scope_swap; } Spec;
_Static_assert(sizeof(Spec)==272 && sizeof(Directory)==24,"native carriers");
extern void jet_rt_alloc_init(void);
extern void jet_rt_host_arguments(int64_t,char **,char **);
extern Text *jet_rt_string_from_static(const void *,int64_t);
extern void jet_rt_string_drop(Text *);
extern int64_t jet_rt_logical_env_get(Text *,JetString *);
// The command, environment and removal columns are Lists of String values.
extern Spec *jet_process_spec_fields_raw(JetString *,int64_t,bool,JetString *,bool,JetString *,int64_t,JetString *,int64_t,JetString *,int64_t,bool,int64_t,int64_t,int64_t,bool,int64_t,bool,int64_t,bool,int64_t,bool,int64_t,bool,int64_t,bool,bool,void *,bool,JetString *);
extern Spec *jet_rt_handle_clone_process_spec(Spec *);
extern void jet_rt_handle_drop_process_spec(Spec *);
extern bool jet_rt_handle_eq_process_spec(Spec *,Spec *);
extern void jet_process_spec_keep_open_raw(Spec *,int64_t,int64_t,bool,Spec **,bool *,int64_t *,int64_t *);
extern int64_t jet_std_env_try_set(JetString *,JetString *,void **);
extern int64_t jet_std_env_unset(JetString *,bool *,void **);
extern void jet_rt_handle_drop_env_error(void *);
static Text *text(const char *s){ return jet_rt_string_from_static(s,(int64_t)strlen(s)); }
static Spec *fields(JetString *cmd,JetString *names,JetString *values,Text *wire){return jet_process_spec_fields_raw(cmd,1,false,NULL,true,names,2,values,1,NULL,0,true,1,2,1,true,23,true,99,false,0,false,0,false,0,false,false,NULL,true,JET_STRING_ARG(wire));}
static void adapters(void){
 Text *wire=text("policy");
 JetString cmd[]={jet_string_static("echo")},names[]={jet_string_static("A"),jet_string_static("ignored")},values[]={jet_string_static("v")}; Spec *s=fields(cmd,names,values,wire);
 assert(s->clear==1&&s->cmd->len==1&&s->set->len==1&&s->remove->len==0&&!s->directories);
 const JetString *word=s->cmd->data;assert(jet_string_len(word)==4&&!memcmp(jet_string_data(word),"echo",4));
 assert(s->in&&*s->in==1&&s->out==2&&s->err==1&&*s->timeout==23&&*s->output==99&&!s->cpu&&!s->memory&&!s->files&&!s->terminal);
 assert(s->wire==&s->wire_text&&jet_string_is_inline(s->wire)&&jet_string_len(s->wire)==6&&!memcmp(jet_string_data(s->wire),"policy",6));
 int fd=open("/tmp",O_RDONLY|O_DIRECTORY|O_CLOEXEC);assert(fd>=0);
 struct { unsigned char before; bool value; unsigned char after; } supported={0x5a,false,0xa5};
 // The route consumes the spec it is given (a clone of s, as the compiler
 // passes a spec another holder keeps) and returns it with the new row.
 Spec *given=jet_rt_handle_clone_process_spec(s);
 Spec *attached=NULL;int64_t assigned=-2,error=-3;
 jet_process_spec_keep_open_raw(given,fd,100,true,&attached,&supported.value,&assigned,&error);
 assert(supported.before==0x5a&&supported.after==0xa5&&supported.value&&error==0&&assigned>=100);
 assert(attached==given&&!s->directories&&attached->directories->len==1);
 Directory *row=attached->directories->data;assert(row->owner&&row->child==100&&row->as_cwd==1);
 assert(fcntl((int)assigned,F_GETFD)&FD_CLOEXEC);
 // A second pass moves the first row into the returned spec: each passed
 // descriptor keeps one owner and closes once.
 Spec *chained=NULL;int64_t second=-2;
 jet_process_spec_keep_open_raw(attached,fd,101,false,&chained,&supported.value,&second,&error);
 assert(chained==attached&&error==0&&second>=101&&chained->directories->len==2);
 // A slot the spec already passes is refused without a duplicate or a row,
 // and the spec records that first refusal for launch to report.
 Spec *again=NULL;int64_t taken=-2;
 jet_process_spec_keep_open_raw(chained,fd,100,false,&again,&supported.value,&taken,&error);
 assert(again==chained&&supported.value&&taken==-1&&error==0&&chained->directories->len==2&&chained->keep_refusal==-2);
 // A later refusal keeps the first one.
 jet_process_spec_keep_open_raw(chained,fd,2,false,&again,&supported.value,&taken,&error);
 assert(again==chained&&taken==-1&&error==0&&chained->directories->len==2&&chained->keep_refusal==-2);
 Spec *clone=jet_rt_handle_clone_process_spec(chained);assert(jet_rt_handle_eq_process_spec(chained,clone));
 jet_rt_handle_drop_process_spec(chained);assert(fcntl((int)assigned,F_GETFD)>=0&&fcntl((int)second,F_GETFD)>=0);
 jet_rt_handle_drop_process_spec(clone);
 errno=0;assert(fcntl((int)assigned,F_GETFD)==-1&&errno==EBADF);
 errno=0;assert(fcntl((int)second,F_GETFD)==-1&&errno==EBADF);
 // A stdio slot is refused without a duplicate or a row.
 Spec *stdio=NULL;jet_process_spec_keep_open_raw(jet_rt_handle_clone_process_spec(s),fd,2,false,&stdio,&supported.value,&assigned,&error);
 assert(assigned==-1&&error==0&&!stdio->directories&&stdio->keep_refusal==-1);jet_rt_handle_drop_process_spec(stdio);
 Spec *failed=NULL;jet_process_spec_keep_open_raw(jet_rt_handle_clone_process_spec(s),-1,100,false,&failed,&supported.value,&assigned,&error);
 assert(supported.value&&assigned==-1&&error==EBADF&&!failed->directories&&failed->keep_refusal==EBADF&&!jet_rt_handle_eq_process_spec(s,failed));
 failed->keep_refusal=0;assert(jet_rt_handle_eq_process_spec(s,failed));
 jet_rt_handle_drop_process_spec(failed);jet_rt_handle_drop_process_spec(s);close(fd);
 jet_rt_string_drop(wire);
}
static void environment(void){
 Text *name=text("JET_PROCESS_ROUTES_WITNESS_PRIVATE"),*value=text("logical"),*bad=text("bad=name");void *error=(void *)(uintptr_t)0x1234;
 assert(!getenv("JET_PROCESS_ROUTES_WITNESS_PRIVATE"));assert(jet_std_env_try_set(JET_STRING_ARG(name),JET_STRING_ARG(value),&error)==1&&error==(void *)(uintptr_t)0x1234);
 JetString got;assert(jet_rt_logical_env_get(name,&got)==1);assert(jet_string_len(&got)==7&&!memcmp(jet_string_data(&got),"logical",7));jet_rt_string_drop((Text *)(void *)&got);assert(!getenv("JET_PROCESS_ROUTES_WITNESS_PRIVATE"));
 struct { unsigned char before;bool removed;unsigned char after; } slot={0x5a,false,0xa5};
 assert(jet_std_env_unset(JET_STRING_ARG(name),&slot.removed,&error)==1&&slot.removed&&slot.before==0x5a&&slot.after==0xa5);
 assert(jet_std_env_unset(JET_STRING_ARG(name),&slot.removed,&error)==1&&!slot.removed&&slot.before==0x5a&&slot.after==0xa5);
 assert(jet_std_env_try_set(JET_STRING_ARG(bad),JET_STRING_ARG(value),&error)==0&&*(int64_t *)error==0);jet_rt_handle_drop_env_error(error);
 const char invalid_bytes[]={'v',0,'x'};Text *invalid=jet_rt_string_from_static(invalid_bytes,3);
 assert(jet_std_env_try_set(JET_STRING_ARG(name),JET_STRING_ARG(invalid),&error)==0&&*(int64_t *)error==1);jet_rt_handle_drop_env_error(error);
 assert(jet_std_env_unset(JET_STRING_ARG(bad),&slot.removed,&error)==0&&*(int64_t *)error==0);jet_rt_handle_drop_env_error(error);
 jet_rt_string_drop(invalid);jet_rt_string_drop(name);jet_rt_string_drop(value);jet_rt_string_drop(bad);
}
extern char **environ;
int main(int argc,char **argv){jet_rt_alloc_init();jet_rt_host_arguments(argc,argv,environ);adapters();environment();puts("process routes: ok");return 0;}
