/**
 * SPDX-License-Identifier: Apache-2.0
 *
 * Name:        test_encoder.c
 * Description: TLV encoder tests.
 *              Each test encodes a known struct, then validates by running the
 *              result through the trusted decoder and checking field presence
 *              and values.
 * Usage:       Part of the lib.tlv ztest project.
 */

#include "test_message.h"
#include "parent_message.h"

#include <string.h>
#include <zephyr/ztest.h>

/* =========================================================================
 * Fixture
 * ========================================================================= */

struct tlv_encoder_encoder_fixture {
    parent_message_t tx_parent;

    test_message_t tx_child_a;
    test_message_t tx_child_b;

    uint8_t tx_child_a_note[TEST_MESSAGE_NOTE_MAX_LEN];
    uint8_t tx_child_b_note[TEST_MESSAGE_NOTE_MAX_LEN];
};

struct tlv_encoder_decoder_fixture {
    // The decoder struct contains everything the encoder might support
    parent_message_t              rx_parent;
    parent_message_decoder_args_t rx_parent_decoder_args;

    test_message_t                rx_child_a;
    test_message_t                rx_child_b;
    test_message_decoder_args_t   rx_child_a_decoder_args;
    test_message_decoder_args_t   rx_child_b_decoder_args;

    uint8_t rx_child_a_note[TEST_MESSAGE_NOTE_MAX_LEN];
    uint8_t rx_child_b_note[TEST_MESSAGE_NOTE_MAX_LEN];
};

struct tlv_encoder_fixture {
    struct tlv_encoder_encoder_fixture encoder;
    struct tlv_encoder_decoder_fixture decoder;
    uint8_t wire[parent_message_MAX_WIRE_SIZE];
    uint32_t wire_len;
    int encoder_errno_expected;
    bool check_if_frame_empty;
};

static void tlv_encoder_encoder_setup(struct tlv_encoder_fixture *fixture)
{
    memcpy(fixture->encoder.tx_child_a_note, TEST_MESSAGE_NOTE, TEST_MESSAGE_NOTE_MAX_LEN);
    memcpy(fixture->encoder.tx_child_b_note, TEST_MESSAGE_NOTE, TEST_MESSAGE_NOTE_MAX_LEN);
}

static void tlv_encoder_decoder_setup(struct tlv_encoder_fixture *fixture)
{
    /*
     * The decoder supports everything the encoder might produce. The decoder args
     * can be initialized once. The actual rx messages will be filled in tests by the
     * decode functions.
     */
    fixture->decoder.rx_child_a_decoder_args = (test_message_decoder_args_t){
        .note_ptr = fixture->decoder.rx_child_a_note,
        .note_max_len = sizeof(fixture->decoder.rx_child_a_note),
    };

    fixture->decoder.rx_child_b_decoder_args = (test_message_decoder_args_t){
        .note_ptr = fixture->decoder.rx_child_b_note,
        .note_max_len = sizeof(fixture->decoder.rx_child_b_note),
    };

    fixture->decoder.rx_parent_decoder_args = (parent_message_decoder_args_t){
        .child_a = &fixture->decoder.rx_child_a,
        .child_a_args = &fixture->decoder.rx_child_a_decoder_args,
        .child_b = &fixture->decoder.rx_child_b,
        .child_b_args = &fixture->decoder.rx_child_b_decoder_args,
    };
}

static void *tlv_encoder_setup(void)
{
    static struct tlv_encoder_fixture fixture;

    tlv_encoder_encoder_setup(&fixture);
    tlv_encoder_decoder_setup(&fixture);

    return &fixture;
}

static void tlv_encoder_before(void *f)
{
    struct tlv_encoder_fixture *fixture = (struct tlv_encoder_fixture *)f;
    fixture->encoder.tx_parent = TLV_STRUCT_INIT(parent_message, PARENT_MESSAGE_FIELDLIST);
    fixture->encoder.tx_child_a = TLV_STRUCT_INIT(test_message, TEST_MESSAGE_FIELDLIST);
    fixture->encoder.tx_child_b = TLV_STRUCT_INIT(test_message, TEST_MESSAGE_FIELDLIST);

    memset(fixture->wire, 0, sizeof(fixture->wire));
    fixture->wire_len = sizeof(fixture->wire);
    fixture->encoder_errno_expected = 0;
    fixture->check_if_frame_empty = false;
}

ZTEST_SUITE(tlv_encoder, NULL, tlv_encoder_setup, tlv_encoder_before, NULL, NULL);

/* =========================================================================
 * Helpers
 * ========================================================================= */

static void zassert_test_message(const test_message_t *a, const test_message_t *b)
{
    zassert_equal(a->has_value_a, b->has_value_a, "has_value_a mismatch");
    if (a->has_value_a) {
        zassert_equal(a->value_a, b->value_a, "value_a mismatch: got %d expected %d",
                      a->value_a, b->value_a);
    }

    zassert_equal(a->has_value_b, b->has_value_b, "has_value_b mismatch");
    if (a->has_value_b) {
        zassert_equal(a->value_b, b->value_b, "value_b mismatch: got %d expected %d",
                      a->value_b, b->value_b);
    }

    zassert_equal(a->has_value_c, b->has_value_c, "has_value_c mismatch");
    if (a->has_value_c) {
        zassert_equal(a->value_c, b->value_c, "value_c mismatch: got %d expected %d",
                      a->value_c, b->value_c);
    }

    zassert_equal(a->has_float_val, b->has_float_val, "has_float_val mismatch");
    if (a->has_float_val) {
        // This float comparison is safe because we do byte per byte copy
        zassert_equal(a->float_val, b->float_val, "float_val mismatch");
    }

    zassert_equal(a->note_ptr != NULL, b->note_ptr != NULL, "has note_ptr mismatch");
    if (a->note_ptr != NULL) {
        zassert_equal(a->note_len, b->note_len, "note_len mismatch: got %u expected %u",
                      a->note_len, b->note_len);
        zassert_mem_equal(a->note_ptr, b->note_ptr, a->note_len, "note content mismatch");
    }
}

static void zassert_parent_message(const parent_message_t *a, const parent_message_t *b)
{
    zassert_equal(a->child_a != NULL, b->child_a != NULL, "has child_a mismatch");
    if (a->child_a != NULL) {
        zassert_test_message(a->child_a, b->child_a);
    }

    zassert_equal(a->child_b != NULL, b->child_b != NULL, "has child_b mismatch");
    if (a->child_b != NULL) {
        zassert_test_message(a->child_b, b->child_b);
    }
}

static void test_message_common_test(struct tlv_encoder_fixture *fixture)
{
    uint8_t *wire = fixture->wire;
    int wire_len = fixture->wire_len;
    int err;

    // This function assumes the caller sets tx_child_a fields
    test_message_t *tx = &fixture->encoder.tx_child_a;

    wire_len = test_message_encode(tx, wire, wire_len);
    err = (wire_len < 0) ? wire_len : 0;
    zassert_equal(err, fixture->encoder_errno_expected, "encode returned %d, expected %d", err, fixture->encoder_errno_expected);
    if (err < 0) {
        // Early return when error was expected
        return;
    }

    if (fixture->check_if_frame_empty) {
        zassert_equal(wire_len, 0, "frame is not empty");
    }

    /*
     * Transmit buffer to receiver
     */

    test_message_t *rx = &fixture->decoder.rx_child_a;
    test_message_decoder_args_t *rx_decoder_args = &fixture->decoder.rx_child_a_decoder_args;

    err = test_message_decode(rx, rx_decoder_args, wire, wire_len);
    zassert_true(err >= 0, "decode returned %d", err);
    zassert_test_message(tx, rx);
}

static void parent_message_common_test(struct tlv_encoder_fixture *fixture)
{
    uint8_t *wire = fixture->wire;
    int wire_len = fixture->wire_len;
    int err;

    // This function assumes the caller sets tx_parent fields
    parent_message_t *tx = &fixture->encoder.tx_parent;

    wire_len = parent_message_encode(tx, wire, wire_len);
    err = (wire_len < 0) ? wire_len : 0;
    zassert_equal(err, fixture->encoder_errno_expected, "encode returned %d, expected %d", err, fixture->encoder_errno_expected);
    if (err < 0) {
        return;
    }

    if (fixture->check_if_frame_empty) {
        zassert_equal(wire_len, 0, "frame is not empty");
        return;
    }

    /*
     * Transmit buffer to receiver
     */

    parent_message_t *rx = &fixture->decoder.rx_parent;
    parent_message_decoder_args_t *rx_decoder_args = &fixture->decoder.rx_parent_decoder_args;

    wire_len = parent_message_decode(rx, rx_decoder_args, wire, wire_len);
    err = (wire_len < 0) ? wire_len : 0;
    zassert_ok(err, "decode returned %d", err);
    zassert_parent_message(tx, rx);
}

/* =========================================================================
 * Encode tests
 * ========================================================================= */

ZTEST_F(tlv_encoder, test_encode_nothing)
{
    fixture->check_if_frame_empty = true;
    test_message_common_test(fixture);
    parent_message_common_test(fixture);
}

ZTEST_F(tlv_encoder, test_encode_varint)
{
    test_message_t *tx = &fixture->encoder.tx_child_a;
    tx->has_value_a = true;
    tx->value_a     = -35;
    tx->has_value_b = true;
    tx->value_b     = 0;
    tx->has_value_c = true;
    tx->value_c     = 1234567890;

    test_message_common_test(fixture);
}

ZTEST_F(tlv_encoder, test_encode_float)
{
    test_message_t *tx = &fixture->encoder.tx_child_a;
    tx->has_float_val = true;
    tx->float_val     = 3.0f;

    test_message_common_test(fixture);
}

ZTEST_F(tlv_encoder, test_encode_bytes_payload)
{
    test_message_t *tx = &fixture->encoder.tx_child_a;
    tx->note_ptr = fixture->encoder.tx_child_a_note;
    tx->note_len = sizeof(fixture->encoder.tx_child_a_note);

    test_message_common_test(fixture);
}

ZTEST_F(tlv_encoder, test_encode_bytes_payload_truncated)
{
    test_message_t *tx = &fixture->encoder.tx_child_a;
    tx->note_ptr = fixture->encoder.tx_child_a_note;
    tx->note_len = sizeof(fixture->encoder.tx_child_a_note) / 2;

    test_message_common_test(fixture);
}

ZTEST_F(tlv_encoder, test_encode_tlv_message)
{
    test_message_t *tx_child_a = &fixture->encoder.tx_child_a;
    tx_child_a->has_float_val = true;
    tx_child_a->float_val     = 3.0f;
    
    test_message_t *tx_child_b = &fixture->encoder.tx_child_b;
    tx_child_b->has_value_a = true;
    tx_child_b->value_a     = -35;
    tx_child_b->note_ptr= fixture->encoder.tx_child_a_note;
    tx_child_b->note_len = sizeof(fixture->encoder.tx_child_a_note);

    parent_message_t *tx_parent = &fixture->encoder.tx_parent;
    tx_parent->child_a = NULL; // We do that on purpose to verify that tx_child_a is absent
    tx_parent->child_b = tx_child_b;

    parent_message_common_test(fixture);
}

ZTEST_F(tlv_encoder, test_encode_tlv_message_of_size_0)
{
    test_message_t *tx_child_a = &fixture->encoder.tx_child_a;
    test_message_t *tx_child_b = &fixture->encoder.tx_child_b;
    parent_message_t *tx_parent = &fixture->encoder.tx_parent;
    tx_parent->child_a = tx_child_a;
    tx_parent->child_b = tx_child_b;

    /**
     * Weird case. The parent message HAS the child messages.
     * But both child messages contains nothing.
     * This shouldn't send anything on the wire.
     */

    fixture->check_if_frame_empty = true;
    parent_message_common_test(fixture);
}

ZTEST_F(tlv_encoder, test_encode_everything)
{
    test_message_t *tx_child_a = &fixture->encoder.tx_child_a;
    tx_child_a->has_value_a = true;
    tx_child_a->value_a     = -35;
    tx_child_a->has_value_b = true;
    tx_child_a->value_b     = 0;
    tx_child_a->has_value_c = true;
    tx_child_a->value_c     = 1234567890;
    tx_child_a->has_float_val = true;
    tx_child_a->float_val     = 3.0f;
    tx_child_a->note_ptr= fixture->encoder.tx_child_a_note;
    tx_child_a->note_len = sizeof(fixture->encoder.tx_child_a_note);

    uint8_t buff[] = {1, 2, 3, 4, 5, 6};
    test_message_t *tx_child_b = &fixture->encoder.tx_child_b;
    tx_child_b->has_value_a = true;
    tx_child_b->value_a     = 1;
    tx_child_b->has_value_b = true;
    tx_child_b->value_b     = 2;
    tx_child_b->has_value_c = true;
    tx_child_b->value_c     = 3;
    tx_child_b->has_float_val = true;
    tx_child_b->float_val     = 5.0f;
    tx_child_b->note_ptr= buff;
    tx_child_b->note_len = sizeof(buff);

    parent_message_t *tx_parent = &fixture->encoder.tx_parent;
    tx_parent->child_a = tx_child_a;
    tx_parent->child_b = tx_child_b;

    parent_message_common_test(fixture);
}

/* =========================================================================
 * Common error tests
 * ========================================================================= */

ZTEST_F(tlv_encoder, test_encode_wire_len_too_small)
{
    uint8_t buff[] = {1, 2, 3, 4, 5, 6};
    test_message_t *tx = &fixture->encoder.tx_child_a;
    tx->has_value_b = true;
    tx->value_b     = 20;
    tx->note_ptr= buff;
    tx->note_len = sizeof(buff);

    /*
     * This is encoded as [2][1][20] [5][6][1][2][3][4][5][6], so 11 bytes total.
     * It should pass with a buffer of 11 bytes, but fail with a buffer of 10 bytes.
     */

    fixture->wire_len = 11;
    fixture->encoder_errno_expected = 0;
    test_message_common_test(fixture);

    fixture->wire_len = 10;
    fixture->encoder_errno_expected = -ENOBUFS;
    test_message_common_test(fixture);

    fixture->wire_len = 0;
    fixture->encoder_errno_expected = -ENOBUFS;
    test_message_common_test(fixture);

    fixture->wire_len = -1;
    fixture->encoder_errno_expected = -EINVAL;
    test_message_common_test(fixture);
}

ZTEST_F(tlv_encoder, test_encode_bad_params)
{
    int err;

    test_message_t *tx = &fixture->encoder.tx_child_a;
    tx->has_value_b = true;
    tx->value_b     = 20;

    // tx NULL
    err = test_message_encode(NULL, fixture->wire, fixture->wire_len);
    zassert_equal(err, -EINVAL, "encode should return -EINVAL, got %d", err);

    // buf NULL
    err = test_message_encode(tx, NULL, fixture->wire_len);
    zassert_equal(err, -EINVAL, "encode should return -EINVAL, got %d", err);
}
