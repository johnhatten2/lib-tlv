/*
 * parent_message.h
 *
 * Parent TLV message used by the TLV test suites.
 * Wraps two test_message fields to exercise TLV_MESSAGE encoding/decoding.
 */

#ifndef PARENT_MESSAGE_H
#define PARENT_MESSAGE_H

#include <zephyr-shared/lib/tlv.h>
#include "test_message.h"

#define PARENT_MESSAGE_FIELDLIST(X, a)                                \
    X(a, child_a, 10, TLV_MESSAGE, test_message)                      \
    X(a, child_b, 20, TLV_MESSAGE, test_message)

TLV_MESSAGE_DECLARE(parent_message, PARENT_MESSAGE_FIELDLIST)

#endif /* PARENT_MESSAGE_H */
