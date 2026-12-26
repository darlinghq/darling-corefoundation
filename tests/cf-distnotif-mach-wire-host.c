#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "CoreFoundation/CFDistributedNotification_Private.h"

#define TEST_COMPLEX_BIT 0x80000000u
#define TEST_PORT_DESC_TYPE 0u

typedef struct {
    uint32_t msgh_bits;
    uint32_t msgh_size;
    uint32_t msgh_remote_port;
    uint32_t msgh_local_port;
    uint32_t msgh_voucher_port;
    int32_t msgh_id;
} test_mach_msg_header_t;

typedef struct {
    uint32_t msgh_descriptor_count;
} test_mach_msg_body_t;

typedef struct {
    uint32_t name;
    uint32_t pad1;
    uint16_t pad2;
    uint8_t disposition;
    uint8_t type;
} test_mach_msg_port_descriptor_t;

typedef struct {
    test_mach_msg_header_t header;
    test_mach_msg_body_t body;
    test_mach_msg_port_descriptor_t port;
    uint8_t length[4];
} test_cfdn_mach_head_t;

static int parse_wire_head(const test_mach_msg_header_t *msg, uint32_t *out_len, uint32_t *out_port) {
    if (out_len != NULL) *out_len = 0;
    if (out_port != NULL) *out_port = 0;
    if (msg == NULL || !(msg->msgh_bits & TEST_COMPLEX_BIT) || msg->msgh_size < sizeof(test_cfdn_mach_head_t))
        return 0;
    const test_cfdn_mach_head_t *head = (const test_cfdn_mach_head_t *)msg;
    if (head->body.msgh_descriptor_count != 1 || head->port.type != TEST_PORT_DESC_TYPE)
        return 0;
    uint32_t len = 0;
    for (int i = 0; i < 4; i++) len |= (uint32_t)head->length[i] << (8 * i);
    if (len > msg->msgh_size - sizeof(test_cfdn_mach_head_t) || len > CFDN_MACH_MAX_PAYLOAD)
        return 0;
    if (out_len != NULL) *out_len = len;
    if (out_port != NULL) *out_port = head->port.name;
    return 1;
}

static void encode_len_le(uint8_t out[4], uint32_t len) {
    for (int i = 0; i < 4; i++) out[i] = (uint8_t)(len >> (8 * i));
}

static int g_checks = 0;
static int g_fails = 0;

static void check(int cond, const char *name) {
    g_checks++;
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        g_fails++;
    }
}

int main(void) {
    _Static_assert(sizeof(test_cfdn_mach_head_t) == 44, "CFDNMachHead must match 32/64-bit Mach layout (44 bytes)");
    _Static_assert(CFDN_MACH_MSGID_REPLY == CFDN_MACH_MSGID + 1, "reply msgid");
    _Static_assert(CFDN_MACH_MAX_PAYLOAD > CFDN_MAX_USERINFO, "payload cap covers userinfo cap");

    uint8_t buf[128];
    test_cfdn_mach_head_t *h = (test_cfdn_mach_head_t *)buf;
    uint32_t out_len = 99, out_port = 99;

    /* Valid payload */
    memset(buf, 0, sizeof(buf));
    h->header.msgh_bits = TEST_COMPLEX_BIT;
    h->header.msgh_size = (uint32_t)(sizeof(*h) + 12);
    h->body.msgh_descriptor_count = 1;
    h->port.name = 0x2807u;
    h->port.type = TEST_PORT_DESC_TYPE;
    encode_len_le(h->length, 9u);
    check(parse_wire_head(&h->header, &out_len, &out_port) == 1, "valid payload accepted");
    check(out_len == 9u && out_port == 0x2807u, "valid len and port decoded");

    /* Empty payload */
    h->header.msgh_size = (uint32_t)sizeof(*h);
    encode_len_le(h->length, 0u);
    check(parse_wire_head(&h->header, &out_len, &out_port) == 1 && out_len == 0u, "empty payload accepted");

    /* Truncated header */
    h->header.msgh_size = (uint32_t)(sizeof(*h) - 1);
    check(parse_wire_head(&h->header, &out_len, &out_port) == 0, "truncated header rejected");

    /* Non-complex header */
    h->header.msgh_size = (uint32_t)sizeof(*h);
    h->header.msgh_bits = 0;
    check(parse_wire_head(&h->header, &out_len, &out_port) == 0, "non-complex header rejected");

    /* Wrong descriptor count */
    h->header.msgh_bits = TEST_COMPLEX_BIT;
    h->body.msgh_descriptor_count = 2;
    check(parse_wire_head(&h->header, &out_len, &out_port) == 0, "descriptor count != 1 rejected");

    /* Wrong descriptor type */
    h->body.msgh_descriptor_count = 1;
    h->port.type = 1;
    check(parse_wire_head(&h->header, &out_len, &out_port) == 0, "non-port descriptor rejected");

    /* Length exceeds msgh_size */
    h->port.type = TEST_PORT_DESC_TYPE;
    h->header.msgh_size = (uint32_t)(sizeof(*h) + 8);
    encode_len_le(h->length, 9u);
    check(parse_wire_head(&h->header, &out_len, &out_port) == 0, "len > remaining size rejected");

    /* Length exceeds CFDN_MACH_MAX_PAYLOAD */
    h->header.msgh_size = 0xffffffffu;
    encode_len_le(h->length, CFDN_MACH_MAX_PAYLOAD + 1u);
    check(parse_wire_head(&h->header, &out_len, &out_port) == 0, "len > CFDN_MACH_MAX_PAYLOAD rejected");

    /* CFDN_ShouldDeliver truth table incl. suspended coalesce/hold quirk */
    check(CFDN_ShouldDeliver(0, 0, 1) == 1, "unsuspended drop delivers");
    check(CFDN_ShouldDeliver(0, 0, 2) == 1, "unsuspended coalesce delivers");
    check(CFDN_ShouldDeliver(0, 0, 3) == 1, "unsuspended hold delivers");
    check(CFDN_ShouldDeliver(0, 0, 4) == 1, "unsuspended immediate delivers");
    check(CFDN_ShouldDeliver(1, 0, 1) == 0, "suspended drop suppressed");
    check(CFDN_ShouldDeliver(1, 0, 2) == 1, "suspended coalesce delivers (quirk)");
    check(CFDN_ShouldDeliver(1, 0, 3) == 0, "suspended hold suppressed (quirk)");
    check(CFDN_ShouldDeliver(1, 0, 4) == 1, "suspended immediate delivers");
    check(CFDN_ShouldDeliver(1, 1, 1) == 1, "suspended forced immediate overrides drop");
    check(CFDN_ShouldDeliver(1, 1, 3) == 1, "suspended forced immediate overrides hold");

    if (g_fails != 0) {
        fprintf(stderr, "FAILED %d/%d checks\n", g_fails, g_checks);
        return 1;
    }
    printf("PASS: %d/%d checks\n", g_checks, g_checks);
    return 0;
}
