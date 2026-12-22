#include <stdint.h>

// The memory checker's frames the running task has open: its thread block (the
// GS base) holds their list at byte 184, and the list's first word counts them
// (JetRuntime Sentry.jet jet_rt_sentry_frame_enter).
int64_t live_frames(void) {
    int64_t *list;
    __asm__("movq %%gs:184, %0" : "=r"(list));
    return list ? list[0] : 0;
}
