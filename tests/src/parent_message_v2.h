/*
 * parent_message_v2.h
 *
 * Future version of parent_message.h.
 * Schema evolution demo: all v1 tags (10, 20) are preserved unchanged.
 * New fields are added on fresh tags; a v1 decoder will skip them safely.
 *
 * Fields inherited from v1:
 *   child_a     (tag 10) TLV_MESSAGE test_message
 * Fields deprecated from v1:
 *   child_b     (tag 20) TLV_MESSAGE test_message
 * New fields added in v2 (one of each field type):
 *   version     (tag 30) VARINT
 *   scale       (tag 40) FLOAT
 *   description (tag 50) BYTES_PAYLOAD
 *   child_c     (tag 60) TLV_MESSAGE test_message
 */

#ifndef PARENT_MESSAGE_V2_H
#define PARENT_MESSAGE_V2_H

#include <zephyr-shared/lib/tlv.h>
#include "test_message.h"

#define PARENT_MESSAGE_V2_DESCRIPTION           TEST_MESSAGE_NOTE
#define PARENT_MESSAGE_V2_DESCRIPTION_MAX_LEN   TEST_MESSAGE_NOTE_MAX_LEN

#define PARENT_MESSAGE_V2_FIELDLIST(X, a)                                          \
    X(a, child_a,     10, TLV_MESSAGE,    test_message)                            \
    /*X(a, child_b,     20, TLV_MESSAGE,    test_message) --- DEPRECATED */        \
    X(a, version,     30, VARINT)                                                  \
    X(a, scale,       40, FLOAT)                                                   \
    X(a, description, 50, BYTES_PAYLOAD,  PARENT_MESSAGE_V2_DESCRIPTION_MAX_LEN)  \
    X(a, child_c,     60, TLV_MESSAGE,    test_message)

TLV_MESSAGE_DECLARE(parent_message_v2, PARENT_MESSAGE_V2_FIELDLIST)

#endif /* PARENT_MESSAGE_V2_H */
