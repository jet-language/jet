// The host of the CompilerFS fragment: a program's main whose environment names
// no REPL project root asks twice, takes over another start whose environment
// names one, as a shared-Core server's child does, and asks again.
#define _GNU_SOURCE
#include <stdint.h>
#include <stdlib.h>
extern char **environ;
extern void jet_rt_host_main_arguments(int64_t, char **, char **);
extern int64_t jet_rt_host_restart(int64_t, char **, char **);
extern int64_t jet_rt_main(void (*entry)(void));
extern void jet_rt_process_entry_return(void);
extern int64_t jet_rt_compiler_fs_root_fixture(void);
static char *next_argv[] = {"client", NULL};
// envp's NULL, then an empty auxiliary vector (AT_NULL).
static char *next_envp[] = {"JET_REPL_FS_ROOT=/project", NULL, NULL, NULL};
static int result = 1;

static void entry(void) {
    if (jet_rt_compiler_fs_root_fixture() != 0 || jet_rt_compiler_fs_root_fixture() != 0) result = 2;
    else if (jet_rt_host_restart(1, next_argv, next_envp) != 0) result = 3;
    else if (jet_rt_compiler_fs_root_fixture() != 1) result = 4;
    else result = 0;
    jet_rt_process_entry_return();
}

int main(int argc, char **argv) {
    if (unsetenv("JET_REPL_FS_ROOT")) return 100;
    jet_rt_host_main_arguments(argc, argv, environ);
    int64_t status = jet_rt_main(entry);
    return status != 0 ? (int)status : result;
}
