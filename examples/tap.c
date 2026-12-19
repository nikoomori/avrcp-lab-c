#include "avrcp_lab.h"
#include <stdio.h>

static void dump(const char *kind, const rc_frame *f)
{
    printf("%s", kind);
    for (size_t i = 0; i < RC_FRAME_SIZE; ++i) {
        printf(" %02X", (unsigned)f->bytes[i]);
    }
    puts("");
}

int main(void)
{
    rc_session s;
    if (rc_init(&s, 100) != RC_OK) {
        return 1;
    }
    for (unsigned phase = 0; phase < 2; ++phase) {
        rc_frame cmd, rsp;
        uint32_t t = phase * 70u;
        if (rc_send(&s, RC_PLAY, phase == 1, t, &cmd) != RC_OK) {
            return 1;
        }
        dump(phase == 0 ? "PRESS  " : "RELEASE", &cmd);
        if (rc_reply(cmd.bytes, RC_FRAME_SIZE, RC_ACCEPTED, &rsp) != RC_OK) {
            return 1;
        }
        dump("ACCEPT ", &rsp);
        if (rc_receive(&s, rsp.bytes, RC_FRAME_SIZE, t + 12u) != RC_DONE) {
            return 1;
        }
    }
    return 0;
}
