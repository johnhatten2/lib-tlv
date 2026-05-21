/**
 * SPDX-License-Identifier: Apache-2.0
 *
 * Name:        test_decoder.c
 * Description: TLV decoder tests.
 *              The sender always encodes parent_message_v2 while the receiver
 *              always decodes parent_message, validating forward-compatible
 *              schema evolution behavior.
 * Usage:       Part of the lib.tlv ztest project.
 */

#include "parent_message.h"
#include "parent_message_v2.h"
#include "test_message.h"

#include <errno.h>
#include <string.h>
#include <zephyr/ztest.h>

// Defined once for both test_encoder.c and test_decoder.c
TLV_MESSAGE_DEFINE_ENCODER(test_message, TEST_MESSAGE_FIELDLIST)
TLV_MESSAGE_DEFINE_DECODER(test_message, TEST_MESSAGE_FIELDLIST)
TLV_MESSAGE_DEFINE_ENCODER(parent_message, PARENT_MESSAGE_FIELDLIST)
TLV_MESSAGE_DEFINE_DECODER(parent_message, PARENT_MESSAGE_FIELDLIST)
TLV_MESSAGE_DEFINE_ENCODER(parent_message_v2, PARENT_MESSAGE_V2_FIELDLIST)

/* =========================================================================
 * Fixture
 * ========================================================================= */

struct tlv_decoder_encoder_fixture {
    parent_message_v2_t tx_parent;

    test_message_t tx_child_a;
    test_message_t tx_child_c;

    uint8_t tx_description[PARENT_MESSAGE_V2_DESCRIPTION_MAX_LEN];
    uint8_t tx_child_a_note[TEST_MESSAGE_NOTE_MAX_LEN];
    uint8_t tx_child_c_note[TEST_MESSAGE_NOTE_MAX_LEN];
};

struct tlv_decoder_decoder_fixture {
    parent_message_t rx_parent;
    parent_message_decoder_args_t rx_parent_decoder_args;

    test_message_t rx_child_a;
    test_message_decoder_args_t rx_child_a_decoder_args;

    test_message_t rx_child_b;
    test_message_decoder_args_t rx_child_b_decoder_args;

    uint8_t rx_child_a_note[TEST_MESSAGE_NOTE_MAX_LEN];
};

struct tlv_decoder_fixture {
    struct tlv_decoder_encoder_fixture encoder;
    struct tlv_decoder_decoder_fixture decoder;
    uint8_t wire[parent_message_v2_MAX_WIRE_SIZE];
    uint32_t wire_len;
    bool check_if_frame_empty;
    int decoder_errno_expected;
};

static void *tlv_decoder_setup(void)
{
    static struct tlv_decoder_fixture fixture;

    memcpy(fixture.encoder.tx_description, PARENT_MESSAGE_V2_DESCRIPTION,
           PARENT_MESSAGE_V2_DESCRIPTION_MAX_LEN);
    memcpy(fixture.encoder.tx_child_a_note, TEST_MESSAGE_NOTE, TEST_MESSAGE_NOTE_MAX_LEN);
    memcpy(fixture.encoder.tx_child_c_note, TEST_MESSAGE_NOTE, TEST_MESSAGE_NOTE_MAX_LEN);

    return &fixture;
}

static void tlv_decoder_before(void *f)
{
    struct tlv_decoder_fixture *fixture = (struct tlv_decoder_fixture *)f;

    fixture->encoder.tx_parent = TLV_STRUCT_INIT(parent_message_v2, PARENT_MESSAGE_V2_FIELDLIST);
    fixture->encoder.tx_child_a = TLV_STRUCT_INIT(test_message, TEST_MESSAGE_FIELDLIST);
    fixture->encoder.tx_child_c = TLV_STRUCT_INIT(test_message, TEST_MESSAGE_FIELDLIST);

    fixture->decoder.rx_child_a_decoder_args = (test_message_decoder_args_t){ 0 };
    fixture->decoder.rx_child_b_decoder_args = (test_message_decoder_args_t){ 0 };
    fixture->decoder.rx_parent_decoder_args = (parent_message_decoder_args_t){ 0 };

    memset(fixture->wire, 0, sizeof(fixture->wire));
    fixture->wire_len = sizeof(fixture->wire);
    fixture->check_if_frame_empty = false;
    fixture->decoder_errno_expected = 0;
}

ZTEST_SUITE(tlv_decoder, NULL, tlv_decoder_setup, tlv_decoder_before, NULL, NULL);

/* =========================================================================
 * Helpers
 * ========================================================================= */

static void zassert_test_message(const test_message_t *tx, const test_message_t *rx,
                                 const test_message_decoder_args_t *rx_args)
{
    zassert_equal(rx->has_value_a, tx->has_value_a, "has_value_a mismatch");
    if (tx->has_value_a) {
        zassert_equal(rx->value_a, tx->value_a, "value_a mismatch: got %d expected %d", rx->value_a,
                      tx->value_a);
    }

    zassert_equal(rx->has_value_b, tx->has_value_b, "has_value_b mismatch");
    if (tx->has_value_b) {
        zassert_equal(rx->value_b, tx->value_b, "value_b mismatch: got %d expected %d", rx->value_b,
                      tx->value_b);
    }

    zassert_equal(rx->has_value_c, tx->has_value_c, "has_value_c mismatch");
    if (tx->has_value_c) {
        zassert_equal(rx->value_c, tx->value_c, "value_c mismatch: got %d expected %d", rx->value_c,
                      tx->value_c);
    }

    zassert_equal(rx->has_float_val, tx->has_float_val, "has_float_val mismatch");
    if (tx->has_float_val) {
        zassert_equal(rx->float_val, tx->float_val, "float_val mismatch");
    }

    bool expect_note = (tx->note_ptr != NULL) && (rx_args->note_ptr != NULL);
    zassert_equal(rx->note_ptr != NULL, expect_note, "has note_ptr mismatch");
    if (expect_note) {
        zassert_equal(rx->note_ptr, rx_args->note_ptr, "note_ptr mismatch in decoder args");
        zassert_equal(rx->note_len, tx->note_len, "note_len mismatch: got %u expected %u",
                      rx->note_len, tx->note_len);
        zassert_mem_equal(rx->note_ptr, tx->note_ptr, rx->note_len, "note content mismatch");
    }
}

static void zassert_parent_message(const parent_message_v2_t *tx, const parent_message_t *rx,
                                   const parent_message_decoder_args_t *rx_args)
{
    bool expect_child_a = (tx->child_a != NULL) && (rx_args->child_a != NULL);
    zassert_equal(rx->child_a != NULL, expect_child_a, "has child_a mismatch");
    if (expect_child_a) {
        zassert_equal(rx_args->child_a, rx->child_a, "child_a pointer mismatch in decoder args");
        zassert_test_message(tx->child_a, rx->child_a, rx_args->child_a_args);
    }

    // child_b is deprecated in v2 and should be absent when decoding v2 frames
    zassert_equal(rx->child_b, NULL, "child_b should be absent");

    // The new fields in v2 should be ignored. Nothing to assert here.
}

static void test_message_common_test(struct tlv_decoder_fixture *fixture)
{
    uint8_t *wire = fixture->wire;
    int wire_len = fixture->wire_len;
    int err;

    // This function assumes the caller sets tx_parent fields
    test_message_t *tx = &fixture->encoder.tx_child_a;

    wire_len = test_message_encode(tx, wire, wire_len);
    err = (wire_len < 0) ? wire_len : 0;
    zassert_ok(err, "encode returned %d", err);

    /*
     * Transmit buffer to receiver
     */

    test_message_t *rx = &fixture->decoder.rx_child_a;
    test_message_decoder_args_t *rx_args = &fixture->decoder.rx_child_a_decoder_args;

    wire_len = test_message_decode(rx, rx_args, wire, wire_len);
    err = (wire_len < 0) ? wire_len : 0;
    zassert_equal(err, fixture->decoder_errno_expected, "decode returned %d, expected %d", err, fixture->decoder_errno_expected);
    if (err < 0) {
        // Early return when error was expected
        return;
    }

    zassert_test_message(tx, rx, rx_args);

    if (fixture->check_if_frame_empty) {
        /*
         * The best way to test if the new frame is empty is to try to
         * re-encode it and check that the resulting frame has size 0.
         */
        wire_len = test_message_encode(rx, wire, wire_len);
        zassert_equal(wire_len, 0, "frame is not empty");
    }
}

static void parent_message_common_test(struct tlv_decoder_fixture *fixture)
{
    uint8_t *wire = fixture->wire;
    int wire_len = fixture->wire_len;
    int err;

    // This function assumes the caller sets tx_parent fields
    parent_message_v2_t *tx = &fixture->encoder.tx_parent;

    wire_len = parent_message_v2_encode(tx, wire, wire_len);
    err = (wire_len < 0) ? wire_len : 0;
    zassert_ok(err, "encode returned %d", err);

    /*
     * Transmit buffer to receiver
     */

    parent_message_t *rx = &fixture->decoder.rx_parent;
    parent_message_decoder_args_t *rx_args = &fixture->decoder.rx_parent_decoder_args;

    wire_len = parent_message_decode(rx, rx_args, wire, wire_len);
    err = (wire_len < 0) ? wire_len : 0;
    zassert_equal(err, fixture->decoder_errno_expected, "decode returned %d, expected %d", err,
                  fixture->decoder_errno_expected);
    if (err < 0) {
        // Early return when error was expected
        return;
    }
    zassert_parent_message(tx, rx, rx_args);

    if (fixture->check_if_frame_empty) {
        /*
         * The best way to test if the new frame is empty is to try to
         * re-encode it and check that the resulting frame has size 0.
         */
        wire_len = parent_message_encode(rx, wire, wire_len);
        zassert_equal(wire_len, 0, "frame is not empty");
    }
}

/* =========================================================================
 * Basic decode tests
 * ========================================================================= */

ZTEST_F(tlv_decoder, test_decode_empty_frame)
{
    fixture->check_if_frame_empty = true;
    test_message_common_test(fixture);
    parent_message_common_test(fixture);
}

ZTEST_F(tlv_decoder, test_decode_varint)
{
    test_message_t *tx = &fixture->encoder.tx_child_a;
    tx->has_value_a = true;
    tx->value_a = -35;
    tx->has_value_b = true;
    tx->value_b = 0;
    tx->has_value_c = true;
    tx->value_c = 1234567890;

    test_message_decoder_args_t *rx_args = &fixture->decoder.rx_child_a_decoder_args;
    *rx_args = (test_message_decoder_args_t) {0};

    test_message_common_test(fixture);
}

ZTEST_F(tlv_decoder, test_decode_float)
{
    test_message_t *tx = &fixture->encoder.tx_child_a;
    tx->has_float_val = true;
    tx->float_val = 3.0f;

    test_message_decoder_args_t *rx_args = &fixture->decoder.rx_child_a_decoder_args;
    *rx_args = (test_message_decoder_args_t) {0};

    test_message_common_test(fixture);
}

ZTEST_F(tlv_decoder, test_decode_bytes_payload)
{
    test_message_t *tx = &fixture->encoder.tx_child_a;
    tx->note_ptr = fixture->encoder.tx_child_a_note;
    tx->note_len = sizeof(fixture->encoder.tx_child_a_note);

    test_message_decoder_args_t *rx_args = &fixture->decoder.rx_child_a_decoder_args;

    // Normal test
    rx_args->note_ptr = fixture->decoder.rx_child_a_note;
    rx_args->note_max_len = sizeof(fixture->decoder.rx_child_a_note);
    test_message_common_test(fixture);

    // payload ptr not set, field should be ignored, rx should be empty
    rx_args->note_ptr = NULL;
    rx_args->note_max_len = sizeof(fixture->decoder.rx_child_a_note);
    fixture->check_if_frame_empty = true;
    test_message_common_test(fixture);
    fixture->check_if_frame_empty = false;

    // max_len too small
    rx_args->note_ptr = fixture->decoder.rx_child_a_note;
    rx_args->note_max_len = TEST_MESSAGE_NOTE_MAX_LEN - 1;
    fixture->decoder_errno_expected = -EINVAL;
    test_message_common_test(fixture);

    // max_len = 0
    rx_args->note_ptr = fixture->decoder.rx_child_a_note;
    rx_args->note_max_len = 0;
    fixture->decoder_errno_expected = -EINVAL;
    test_message_common_test(fixture);
}

ZTEST_F(tlv_decoder, test_decode_tlv_message)
{
    test_message_t *tx_child = &fixture->encoder.tx_child_a;
    tx_child->has_value_a = true;
    tx_child->value_a = -35;
    tx_child->note_ptr = fixture->encoder.tx_child_a_note;
    tx_child->note_len = sizeof(fixture->encoder.tx_child_a_note);

    parent_message_v2_t *tx_parent = &fixture->encoder.tx_parent;
    tx_parent->child_a = tx_child;

    test_message_decoder_args_t *rx_child_args = &fixture->decoder.rx_child_a_decoder_args;
    parent_message_decoder_args_t *rx_args = &fixture->decoder.rx_parent_decoder_args;

    // Normal test
    rx_child_args->note_ptr = fixture->decoder.rx_child_a_note;
    rx_child_args->note_max_len = sizeof(fixture->decoder.rx_child_a_note);
    rx_args->child_a = &fixture->decoder.rx_child_a;
    rx_args->child_a_args = rx_child_args;
    parent_message_common_test(fixture);

    // rx child_a ptr not set, field should be ignored, rx should be empty
    rx_args->child_a = NULL;
    rx_args->child_a_args = rx_child_args;    
    fixture->check_if_frame_empty = true;
    parent_message_common_test(fixture);
    fixture->check_if_frame_empty = false;

    // rx child_a_args not set, invalid
    rx_args->child_a = &fixture->decoder.rx_child_a;
    rx_args->child_a_args = NULL;
    fixture->decoder_errno_expected = -EINVAL;
    parent_message_common_test(fixture);
    fixture->decoder_errno_expected = 0;

    // child_a decoder returns error
    rx_child_args->note_ptr = fixture->decoder.rx_child_a_note;
    rx_child_args->note_max_len = 0;
    rx_args->child_a = &fixture->decoder.rx_child_a;
    rx_args->child_a_args = rx_child_args;
    fixture->decoder_errno_expected = -EINVAL;
    parent_message_common_test(fixture);
}

ZTEST_F(tlv_decoder, test_decode_tlv_message_decodes_to_nothing)
{
    /**
     * child_a expands to nothing, whole frame should be empty. To make this simpler for this
     * single test, I will simulate by hardcoding a known TLV message, which content is not
     * know (ignored) by the decoder.
     */
    #define test_message_v2_tag_reserved 100
    uint8_t buf[] = {parent_message_tag_child_a, 3, test_message_v2_tag_reserved, 1, 1};

    parent_message_t *rx = &fixture->decoder.rx_parent;
    parent_message_decoder_args_t *rx_args = &fixture->decoder.rx_parent_decoder_args;
    rx_args->child_a = &fixture->decoder.rx_child_a;
    rx_args->child_a_args = &fixture->decoder.rx_child_a_decoder_args;

    int wire_len = parent_message_decode(rx, rx_args, buf, sizeof(buf));
    int err = (wire_len < 0) ? wire_len : 0;
    zassert_ok(err, "decode returned %d", err);
    zassert_not_null(rx->child_a, "child_a should be set");

    // Make sure the test message is empty
    test_message_t temp = TLV_STRUCT_INIT(test_message, TEST_MESSAGE_FIELDLIST);
    zassert_equal(memcmp(rx->child_a, &temp, sizeof(test_message_t)), 0, "child_a should be empty");

    // Re-encode the parent frame and make sure the result is empty as well
    wire_len = parent_message_encode(rx, buf, sizeof(buf));
    zassert_equal(wire_len, 0, "frame is not empty");
}

/* =========================================================================
 * Schema mismatch tests
 * ========================================================================= */

ZTEST_F(tlv_decoder, test_skip_unknown_fields_from_future_parent_message)
{
    // None of these fields are supported by the decoder yet...
    test_message_t *tx_child_c = &fixture->encoder.tx_child_c;
    tx_child_c->has_value_a = true;
    tx_child_c->value_a = 77;
    tx_child_c->has_float_val = true;
    tx_child_c->float_val = 7.0f;
    tx_child_c->note_ptr = fixture->encoder.tx_child_c_note;
    tx_child_c->note_len = sizeof(fixture->encoder.tx_child_c_note);

    parent_message_v2_t *tx_parent = &fixture->encoder.tx_parent;
    tx_parent->has_version = true;
    tx_parent->version = 2;
    tx_parent->has_scale = true;
    tx_parent->scale = 10.5f;
    tx_parent->description_ptr = fixture->encoder.tx_description;
    tx_parent->description_len = sizeof(fixture->encoder.tx_description);
    tx_parent->child_c = tx_child_c;

    // But try to grab as much info as possible anyway...
    test_message_decoder_args_t *rx_child_a_args = &fixture->decoder.rx_child_a_decoder_args;
    rx_child_a_args->note_ptr = fixture->decoder.rx_child_a_note;
    rx_child_a_args->note_max_len = sizeof(fixture->decoder.rx_child_a_note);

    parent_message_decoder_args_t *rx_args = &fixture->decoder.rx_parent_decoder_args;
    rx_args->child_a = &fixture->decoder.rx_child_a;
    rx_args->child_a_args = rx_child_a_args;

    // Should result in an empty frame
    fixture->check_if_frame_empty = true;
    parent_message_common_test(fixture);
}

/* =========================================================================
 * Common error tests
 * ========================================================================= */

ZTEST_F(tlv_decoder, test_decode_bad_params)
{
    test_message_t *tx = &fixture->encoder.tx_child_a;
    tx->has_value_b = true;
    tx->value_b     = 20;
    tx->note_ptr = fixture->encoder.tx_child_a_note;
    tx->note_len = sizeof(fixture->encoder.tx_child_a_note);

    //                                  len = 135    135 bytes of data
    // This is encoded as [2][1][20] [5][len1][len2]["lorem ipsum..."].
    int wire_len = test_message_encode(tx, fixture->wire, fixture->wire_len);
    int err = (wire_len < 0) ? wire_len : 0;
    zassert_ok(err, "decode returned %d", err);

    test_message_t *rx = &fixture->decoder.rx_child_a;
    test_message_decoder_args_t *rx_args = &fixture->decoder.rx_child_a_decoder_args;

    // rx null
    err = test_message_decode(NULL, rx_args, fixture->wire, wire_len);
    zassert_equal(err, -EINVAL, "decode should return -EINVAL, got %d", err);

    // rx args null
    err = test_message_decode(rx, NULL, fixture->wire, wire_len);
    zassert_equal(err, -EINVAL, "decode should return -EINVAL, got %d", err);

    // buff null
    err = test_message_decode(rx, rx_args, NULL, wire_len);
    zassert_equal(err, -EINVAL, "decode should return -EINVAL, got %d", err);

    // negative wire len
    err = test_message_decode(rx, rx_args, fixture->wire, -1);
    zassert_equal(err, -EINVAL, "decode should return -EINVAL, got %d", err);

    // wire_len cut after tag
    err = test_message_decode(rx, rx_args, fixture->wire, 4);
    zassert_equal(err, -EINVAL, "decode should return -EINVAL, got %d", err);

    // wire_len cut in middle the LEN
    err = test_message_decode(rx, rx_args, fixture->wire, 5);
    zassert_equal(err, -EINVAL, "decode should return -EINVAL, got %d", err);

    // wire_len cut after len
    err = test_message_decode(rx, rx_args, fixture->wire, 6);
    zassert_equal(err, -EINVAL, "decode should return -EINVAL, got %d", err);

    // wire_len cut in middle of data (first field can still decode)
    err = test_message_decode(rx, rx_args, fixture->wire, 10);
    zassert_equal(err, -EINVAL, "decode should return -EINVAL, got %d", err);

    // wire_len cut after first field
    wire_len = test_message_decode(rx, rx_args, fixture->wire, 3);
    err = (wire_len < 0) ? wire_len : 0;
    zassert_ok(err, "decode returned %d", err);

    // Trick the zassert function into thinking we didn't send the payload
    tx->note_ptr = NULL;
    zassert_test_message(tx, rx, rx_args);
    tx->note_ptr = fixture->encoder.tx_child_a_note;
}
