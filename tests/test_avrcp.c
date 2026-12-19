#include "avrcp_lab.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #expr); \
    exit(EXIT_FAILURE); } } while (0)

static void known_vectors(void)
{
    const uint8_t play[] = {0x30, 0x11, 0x0e, 0, 0x48, 0x7c, 0x44, 0};
    const uint8_t ack[] = {0x32, 0x11, 0x0e, 9, 0x48, 0x7c, 0x44, 0};
    const uint8_t release[] = {0xf0, 0x11, 0x0e, 0, 0x48, 0x7c, 0xcb, 0};
    rc_packet p = {3, RC_PLAY, false, RC_CONTROL};
    rc_frame f;
    CHECK(rc_encode(&p, &f) == RC_OK);
    CHECK(memcmp(f.bytes, play, sizeof play) == 0);
    CHECK(rc_reply(play, sizeof play, RC_ACCEPTED, &f) == RC_OK);
    CHECK(memcmp(f.bytes, ack, sizeof ack) == 0);
    CHECK(rc_reply(ack, sizeof ack, RC_ACCEPTED, &f) == RC_FORMAT);
    CHECK(rc_decode(release, sizeof release, &p) == RC_OK);
    CHECK(p.label == 15 && p.key == RC_NEXT && p.release && p.code == RC_CONTROL);
}

static void all_supported_frames(void)
{
    const rc_key keys[] = {RC_PLAY, RC_PAUSE, RC_NEXT, RC_PREVIOUS};
    const rc_code codes[] = {RC_CONTROL, RC_ACCEPTED, RC_REJECTED, RC_UNSUPPORTED};
    int trials = 0;
    for (uint8_t label = 0; label < 16; ++label) {
        for (int k = 0; k < 4; ++k) {
            for (int c = 0; c < 4; ++c) {
                for (int r = 0; r < 2; ++r) {
                    rc_packet p = {label, keys[k], r != 0, codes[c]};
                    rc_packet decoded;
                    rc_frame f;
                    CHECK(rc_encode(&p, &f) == RC_OK);
                    CHECK(rc_decode(f.bytes, sizeof f.bytes, &decoded) == RC_OK);
                    CHECK(decoded.key == p.key && decoded.code == p.code);
                    CHECK(decoded.release == p.release && decoded.label == p.label);
                    ++trials;
                }
            }
        }
    }
    CHECK(trials == 512);
}

static void invalid_input(void)
{
    const uint8_t play[] = {0x30, 0x11, 0x0e, 0, 0x48, 0x7c, 0x44, 0};
    const struct { size_t pos; uint8_t v; rc_status expected; } changes[] = {
        {0, 0x34, RC_TRANSPORT}, {0, 0x31, RC_TRANSPORT}, {1, 0, RC_TRANSPORT},
        {2, 0x0f, RC_TRANSPORT}, {0, 0x32, RC_FORMAT}, {3, 9, RC_FORMAT},
        {4, 0x49, RC_FORMAT}, {5, 0, RC_FORMAT}, {6, 1, RC_KEY_UNKNOWN}, {7, 2, RC_FORMAT}
    };
    rc_packet sentinel = {7, RC_PAUSE, true, RC_CONTROL};
    for (size_t i = 0; i < sizeof changes / sizeof changes[0]; ++i) {
        uint8_t modified[RC_FRAME_SIZE];
        memcpy(modified, play, sizeof play);
        modified[changes[i].pos] = changes[i].v;
        CHECK(rc_decode(modified, sizeof modified, &sentinel) == changes[i].expected);
        CHECK(sentinel.label == 7 && sentinel.key == RC_PAUSE && sentinel.release);
    }
    for (size_t i = 0; i < RC_FRAME_SIZE; ++i) {
        CHECK(rc_decode(play, i, &sentinel) == RC_SIZE);
    }
    uint8_t extra[9] = {0};
    CHECK(rc_decode(extra, sizeof extra, &sentinel) == RC_SIZE);
    CHECK(rc_decode(NULL, 0, &sentinel) == RC_INVALID);
    CHECK(rc_decode(play, sizeof play, NULL) == RC_INVALID);
    rc_frame f;
    sentinel.label = 16;
    CHECK(rc_encode(&sentinel, &f) == RC_INVALID);
    sentinel.label = 0;
    sentinel.key = (rc_key)0xff;
    CHECK(rc_encode(&sentinel, &f) == RC_KEY_UNKNOWN);
    CHECK(rc_reply(play, sizeof play, RC_CONTROL, &f) == RC_FORMAT);
}

static void transactions(void)
{
    rc_session s;
    rc_frame cmd, rsp;
    CHECK(rc_init(&s, 100) == RC_OK);
    CHECK(rc_send(&s, RC_PAUSE, false, 10, &cmd) == RC_OK);
    CHECK(rc_send(&s, RC_NEXT, true, 12, &rsp) == RC_BUSY);
    CHECK(rc_receive(&s, cmd.bytes, RC_FRAME_SIZE, 14) == RC_UNMATCHED);
    CHECK(rc_reply(cmd.bytes, RC_FRAME_SIZE, RC_ACCEPTED, &rsp) == RC_OK);
    rc_frame wrong = rsp;
    wrong.bytes[0] ^= 0x10;
    CHECK(rc_receive(&s, wrong.bytes, RC_FRAME_SIZE, 20) == RC_UNMATCHED);
    wrong = rsp;
    wrong.bytes[6] = 0x44;
    CHECK(rc_receive(&s, wrong.bytes, RC_FRAME_SIZE, 30) == RC_UNMATCHED);
    wrong = rsp;
    wrong.bytes[6] ^= 0x80;
    CHECK(rc_receive(&s, wrong.bytes, RC_FRAME_SIZE, 40) == RC_UNMATCHED);
    CHECK(rc_receive(&s, rsp.bytes, 4, 50) == RC_SIZE);
    CHECK(rc_receive(&s, rsp.bytes, RC_FRAME_SIZE, 60) == RC_DONE);
    CHECK(rc_receive(&s, rsp.bytes, RC_FRAME_SIZE, 61) == RC_UNMATCHED);
    CHECK(rc_send(&s, RC_PAUSE, true, 70, &cmd) == RC_OK);
    CHECK(rc_reply(cmd.bytes, RC_FRAME_SIZE, RC_REJECTED, &rsp) == RC_OK);
    CHECK(rc_receive(&s, rsp.bytes, RC_FRAME_SIZE, 80) == RC_DENIED);
    CHECK(rc_send(&s, RC_PREVIOUS, false, 85, &cmd) == RC_OK);
    CHECK(rc_reply(cmd.bytes, RC_FRAME_SIZE, RC_UNSUPPORTED, &rsp) == RC_OK);
    CHECK(rc_receive(&s, rsp.bytes, RC_FRAME_SIZE, 90) == RC_NOT_IMPLEMENTED);
}

static void labels_and_deadlines(void)
{
    rc_session s;
    rc_frame cmd, rsp;
    CHECK(rc_init(NULL, 100) == RC_INVALID);
    CHECK(rc_init(&s, 0) == RC_INVALID);
    CHECK(rc_init(&s, 100) == RC_OK);
    CHECK(rc_send(&s, RC_PLAY, false, UINT32_MAX - 49u, &cmd) == RC_OK);
    CHECK(rc_reply(cmd.bytes, RC_FRAME_SIZE, RC_ACCEPTED, &rsp) == RC_OK);
    CHECK(rc_poll(&s, 49) == RC_OK && s.busy);
    CHECK(rc_receive(&s, rsp.bytes, RC_FRAME_SIZE, 50) == RC_TIMEOUT);
    CHECK(rc_receive(&s, rsp.bytes, RC_FRAME_SIZE, 51) == RC_UNMATCHED);
    for (uint32_t i = 1; i <= 32; ++i) {
        uint32_t t = 100 + 10 * i;
        CHECK(rc_send(&s, RC_NEXT, false, t, &cmd) == RC_OK);
        CHECK((cmd.bytes[0] >> 4) == (i & 15u));
        CHECK(rc_reply(cmd.bytes, RC_FRAME_SIZE, RC_ACCEPTED, &rsp) == RC_OK);
        CHECK(rc_receive(&s, rsp.bytes, RC_FRAME_SIZE, t + 1) == RC_DONE);
    }
    CHECK(rc_send(&s, RC_NEXT, false, 500, &cmd) == RC_OK);
    CHECK(rc_send(&s, RC_NEXT, false, 600, &cmd) == RC_TIMEOUT);
    CHECK(!s.busy);
}

int main(void)
{
    known_vectors();
    all_supported_frames();
    invalid_input();
    transactions();
    labels_and_deadlines();
    puts("PASS: 512 round trips, reference frames, invalid inputs, transactions, wrap and timeouts");
    return 0;
}
