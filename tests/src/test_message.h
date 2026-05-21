/*
 * test_message.h
 *
 * test TLV message used by the TLV test suites, that supports every type except
 * nested messages.
 */

#ifndef TEST_MESSAGE_H
#define TEST_MESSAGE_H

#include <zephyr-shared/lib/tlv.h>

/*
 * Lorem ipsum note used to test BYTES_PAYLOAD encoding.
 * Length is 135 characters (> 128), which forces a two-byte length varint
 * on the wire and exercises the multi-byte length encoding path.
 */
#define TEST_MESSAGE_NOTE \
    "Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod" \
    " tempor incididunt ut labore et dolore magna aliqua. Ut enim ad"

#define TEST_MESSAGE_NOTE_MAX_LEN sizeof(TEST_MESSAGE_NOTE)
#define TEST_MESSAGE_BLOB_MAX_LEN 32

#define TEST_MESSAGE_FIELDLIST(X, a)                                  \
    X(a, value_a, 1, VARINT)                                          \
    X(a, value_b, 2, VARINT)                                          \
    X(a, value_c, 3, VARINT)                                          \
    X(a, float_val, 4, FLOAT)                                         \
    X(a, note,    5, BYTES_PAYLOAD, TEST_MESSAGE_NOTE_MAX_LEN)

TLV_MESSAGE_DECLARE(test_message, TEST_MESSAGE_FIELDLIST)

#endif /* TEST_MESSAGE_H */
