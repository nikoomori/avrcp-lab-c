#ifndef AVRCP_LAB_H
#define AVRCP_LAB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Unfragmented AVCTP plus the five-byte AV/C panel PASS THROUGH frame. */
#define RC_FRAME_SIZE 8u

typedef enum {
    RC_PLAY = 0x44, RC_PAUSE = 0x46, RC_NEXT = 0x4b, RC_PREVIOUS = 0x4c
} rc_key;

typedef enum {
    RC_CONTROL = 0x00, RC_UNSUPPORTED = 0x08,
    RC_ACCEPTED = 0x09, RC_REJECTED = 0x0a
} rc_code;

typedef struct {
    uint8_t label;
    rc_key key;
    bool release;
    rc_code code;
} rc_packet;

typedef struct {
    uint8_t bytes[RC_FRAME_SIZE];
} rc_frame;

typedef enum {
    RC_OK, RC_INVALID, RC_SIZE, RC_TRANSPORT, RC_FORMAT, RC_KEY_UNKNOWN,
    RC_BUSY, RC_UNMATCHED, RC_TIMEOUT, RC_DONE, RC_DENIED, RC_NOT_IMPLEMENTED
} rc_status;

typedef struct {
    rc_packet pending;
    uint8_t next_label;
    bool busy;
    uint32_t sent_ms;
    uint32_t timeout_ms;
} rc_session;

/* On failure the destination remains untouched. */
rc_status rc_encode(const rc_packet *packet, rc_frame *out);
rc_status rc_decode(const uint8_t *data, size_t size, rc_packet *out);

/* Target-side helper for a single supported incoming command. */
rc_status rc_reply(const uint8_t *data, size_t size, rc_code reply, rc_frame *out);

/* One outstanding transaction per session. Poll at least once per timeout.
 * Use one monotonic millisecond clock; 32-bit wrap is supported. */
rc_status rc_init(rc_session *s, uint32_t timeout_ms);
rc_status rc_send(rc_session *s, rc_key key, bool release, uint32_t now, rc_frame *out);
rc_status rc_receive(rc_session *s, const uint8_t *data, size_t size, uint32_t now);
rc_status rc_poll(rc_session *s, uint32_t now);

#endif
