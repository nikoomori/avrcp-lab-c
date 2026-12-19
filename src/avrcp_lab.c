#include "avrcp_lab.h"

static bool key_ok(rc_key k)
{
    return k == RC_PLAY || k == RC_PAUSE || k == RC_NEXT || k == RC_PREVIOUS;
}

static bool reply_ok(rc_code c)
{
    return c == RC_ACCEPTED || c == RC_REJECTED || c == RC_UNSUPPORTED;
}

rc_status rc_encode(const rc_packet *p, rc_frame *out)
{
    if (p == NULL || out == NULL || p->label > 15u) {
        return RC_INVALID;
    }
    if (!key_ok(p->key)) {
        return RC_KEY_UNKNOWN;
    }
    if (p->code != RC_CONTROL && !reply_ok(p->code)) {
        return RC_FORMAT;
    }
    /* AVRCP PID 0x110e, panel subunit 0, PASS THROUGH, no extra operands. */
    uint8_t direction = p->code == RC_CONTROL ? 0u : 2u;
    rc_frame f = {{
        (uint8_t)((p->label << 4) | direction), 0x11, 0x0e,
        (uint8_t)p->code, 0x48, 0x7c,
        (uint8_t)((uint8_t)p->key | (p->release ? 0x80u : 0u)), 0
    }};
    *out = f;
    return RC_OK;
}

rc_status rc_decode(const uint8_t *d, size_t size, rc_packet *out)
{
    if (d == NULL || out == NULL) {
        return RC_INVALID;
    }
    if (size != RC_FRAME_SIZE) {
        return RC_SIZE;
    }
    /* Reject fragmented messages, invalid PID flag and other profiles. */
    if ((d[0] & 0x0du) || d[1] != 0x11 || d[2] != 0x0e) {
        return RC_TRANSPORT;
    }
    bool response = (d[0] & 2u) != 0;
    rc_code code = (rc_code)d[3];
    if ((response ? !reply_ok(code) : code != RC_CONTROL) ||
        d[4] != 0x48 || d[5] != 0x7c || d[7] != 0) {
        return RC_FORMAT;
    }
    rc_key key = (rc_key)(d[6] & 0x7fu);
    if (!key_ok(key)) {
        return RC_KEY_UNKNOWN;
    }
    rc_packet decoded = {(uint8_t)(d[0] >> 4), key, (d[6] & 0x80u) != 0, code};
    *out = decoded;
    return RC_OK;
}

rc_status rc_reply(const uint8_t *data, size_t size, rc_code reply, rc_frame *out)
{
    rc_packet p;
    rc_status status = rc_decode(data, size, &p);
    if (status != RC_OK) {
        return status;
    }
    if (p.code != RC_CONTROL || !reply_ok(reply)) {
        return RC_FORMAT;
    }
    p.code = reply;
    return rc_encode(&p, out);
}

rc_status rc_init(rc_session *s, uint32_t timeout_ms)
{
    if (s == NULL || timeout_ms == 0 || timeout_ms >= UINT32_C(2147483648)) {
        return RC_INVALID;
    }
    rc_session fresh = {0};
    fresh.timeout_ms = timeout_ms;
    *s = fresh;
    return RC_OK;
}

rc_status rc_poll(rc_session *s, uint32_t now)
{
    if (s == NULL || !s->timeout_ms) {
        return RC_INVALID;
    }
    if (s->busy && now - s->sent_ms >= s->timeout_ms) {
        s->busy = false;
        return RC_TIMEOUT;
    }
    return RC_OK;
}

rc_status rc_send(rc_session *s, rc_key key, bool release, uint32_t now, rc_frame *out)
{
    if (out == NULL) {
        return RC_INVALID;
    }
    rc_status status = rc_poll(s, now);
    if (status != RC_OK) {
        return status; /* Caller must explicitly decide to retry after timeout. */
    }
    if (s->busy) {
        return RC_BUSY;
    }
    rc_packet p = {s->next_label, key, release, RC_CONTROL};
    status = rc_encode(&p, out);
    if (status == RC_OK) {
        s->busy = true;
        s->pending = p;
        s->sent_ms = now;
        s->next_label = (uint8_t)((s->next_label + 1u) & 0x0fu);
    }
    return status;
}

rc_status rc_receive(rc_session *s, const uint8_t *data, size_t size, uint32_t now)
{
    rc_status status = rc_poll(s, now);
    if (status != RC_OK) {
        return status;
    }
    rc_packet p;
    status = rc_decode(data, size, &p);
    if (status != RC_OK) {
        return status;
    }
    if (!s->busy || p.code == RC_CONTROL || p.label != s->pending.label ||
        p.key != s->pending.key || p.release != s->pending.release) {
        return RC_UNMATCHED;
    }
    s->busy = false;
    if (p.code == RC_ACCEPTED) {
        return RC_DONE;
    }
    return p.code == RC_REJECTED ? RC_DENIED : RC_NOT_IMPLEMENTED;
}
