/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * tlv.h
 *
 * Public API for the TLV engine.
 *
 * Motivation:
 *   This API is used to send struct-like data between two endpoints where each
 *   endpoint may run a different struct version.
 *
 *   Every field is optional on wire. Missing fields are simply absent.
 *   Unknown/new fields are safely skipped by older decoders.
 *   This makes schema evolution tolerant in both directions:
 *     - sender has new fields the receiver does not know
 *     - receiver expects fields not present in older sender payloads
 *
 * Users define a TLV message with a FIELDLIST macro and declare/define it using:
 *   TLV_MESSAGE_DECLARE(prefix, FIELDLIST)           -- declares all types and prototypes
 *   TLV_MESSAGE_DEFINE_ENCODER(prefix, FIELDLIST)    -- defines the encoder function
 *   TLV_MESSAGE_DEFINE_DECODER(prefix, FIELDLIST)    -- defines the decoder function
 * 
 * Alternatively, TLV_STRUCT_INIT(prefix, FIELDLIST) returns a zero-initialized
 * struct literal when needed outside of the public macro entry points.
 *
 * -------------------------------------------------------------------------
 * TLV message model
 * -------------------------------------------------------------------------
 *
 * A TLV message is defined with a FIELDLIST macro:
 *
 *   #define CHILD_MSG_FIELDLIST(X, a) \
 *       X(a, child_value, 1, VARINT)
 *   TLV_MESSAGE_DECLARE(child_msg, CHILD_MSG_FIELDLIST)
 *   TLV_MESSAGE_DEFINE_ENCODER(child_msg, CHILD_MSG_FIELDLIST)
 *   TLV_MESSAGE_DEFINE_DECODER(child_msg, CHILD_MSG_FIELDLIST)
 *
 *   #define MY_MSG_NOTE_MAX_LEN 32
 *   #define MY_MSG_FIELDLIST(X, a) \
 *       X(a, temperature, 1, VARINT) \
 *       X(a, voltage,     2, FLOAT) \
 *       X(a, note,        3, BYTES_PAYLOAD, MY_MSG_NOTE_MAX_LEN) \
 *       X(a, child,       4, TLV_MESSAGE, child_msg)
 *
 * Then declared and defined as:
 *
 *   TLV_MESSAGE_DECLARE(my_msg, MY_MSG_FIELDLIST)
 *   TLV_MESSAGE_DEFINE_ENCODER(my_msg, MY_MSG_FIELDLIST)
 *   TLV_MESSAGE_DEFINE_DECODER(my_msg, MY_MSG_FIELDLIST)
 *
 * Fieldlist row format:
 *   X(a, name, tag, type[, arg])
 *
 * Where:
 *   - name: field identifier (struct member + enum suffix)
 *   - tag : wire tag byte (1..254). 0 and 255 are reserved.
 *   - type: VARINT | FLOAT | BYTES_PAYLOAD | TLV_MESSAGE
 *   - arg : BYTES_PAYLOAD -> max payload bytes (for MAX_WIRE_SIZE)
 *           TLV_MESSAGE   -> nested message prefix token
 *
 * Struct field mapping by type:
 *   - VARINT       -> bool has_<name>; int32_t <name>;
 *   - FLOAT        -> bool has_<name>; float <name>;
 *   - BYTES_PAYLOAD-> uint8_t *<name>_ptr; uint16_t <name>_len;
 *                     uint16_t <name>_max_len;
 *   - TLV_MESSAGE  -> <nested_prefix>_t *<name>;
 *
 * Presence rules:
 *   - VARINT/FLOAT are emitted only if has_<name> is true.
 *   - BYTES_PAYLOAD is emitted only if ptr != NULL and len > 0.
 *   - TLV_MESSAGE is emitted only if pointer is non-NULL.
 *
 * Decode rules:
 *   - Unknown tags are skipped (LEN + payload consumed, message decode continues).
 *   - BYTES_PAYLOAD decode copies payload into user-provided <name>_ptr.
 *   - Decoder validates <name>_ptr != NULL and <name>_max_len >= payload len.
 *   - TLV_MESSAGE decode only writes nested fields when <name> pointer is non-NULL;
 *     otherwise nested payload is skipped.
 *
 * -------------------------------------------------------------------------
 * Generated symbols
 * -------------------------------------------------------------------------
 *
 * TLV_MESSAGE_DECLARE(prefix, FIELDLIST) expands to concrete C like this:
 *
 *   typedef enum {
 *       my_msg_tag_temperature = 1,
 *       my_msg_tag_voltage = 2,
 *       my_msg_tag_note = 3,
 *       my_msg_tag_child = 4,
 *   } my_msg_tag_t;
 *
 *   enum {
 *       my_msg_MAX_WIRE_SIZE =
 *           ((1u + 1u + 5u) + (1u + 1u + 4u) + (1u + 3u + 32u) +
 *            (1u + 3u + child_msg_MAX_WIRE_SIZE) + 0u)
 *   };
 *
 *   typedef struct {
 *       bool has_temperature;
 *       int32_t temperature;
 *       bool has_voltage;
 *       float voltage;
 *       uint8_t *note_ptr;
 *       uint16_t note_len;
 *       uint16_t note_max_len;
 *       child_msg_t *child;
 *   } my_msg_t;
 *
 *   int my_msg_encode(const my_msg_t *msg, uint8_t *buf, int buf_len);
 *   int my_msg_decode(my_msg_t *msg, const my_msg_decoder_args_t *args,
 *                     const uint8_t *buf, int buf_len);
 *
 * TLV_MESSAGE_DEFINE_ENCODER(prefix, FIELDLIST) expands to the encoder function body.
 * TLV_MESSAGE_DEFINE_DECODER(prefix, FIELDLIST) expands to the decoder function body.
 *
 * -------------------------------------------------------------------------
 * Usage example
 * -------------------------------------------------------------------------
 *
 *   // Build tx message
 *   static uint8_t tx_note[] = "hello";
 *   child_msg_t tx_child = {
 *       .has_child_value = true,
 *       .child_value = 7,
 *   };
 *   my_msg_t tx = {
 *       .has_temperature = true,
 *       .temperature = 2500,
 *       .has_voltage = true,
 *       .voltage = 3.3f,
 *       .note_ptr = tx_note,
 *       .note_len = sizeof(tx_note),
 *       .child = &tx_child,
 *   };
 *
 *   // Encode
 *   uint8_t wire[my_msg_MAX_WIRE_SIZE];
 *   int wire_len = my_msg_encode(&tx, wire, sizeof(wire));
 *
 *   // Decode
 *   uint8_t rx_note[MY_MSG_NOTE_MAX_LEN];
 *   child_msg_t rx_child = {0};
 *   my_msg_decoder_args_t rx_args = {
 *       .note_ptr = rx_note,
 *       .note_max_len = sizeof(rx_note),
 *       .child = &rx_child,
 *       .child_args = &child_msg_decoder_args_default,  // or custom args
 *   };
 *   my_msg_t rx = {0};  // or use TLV_STRUCT_INIT(my_msg, MY_MSG_FIELDLIST)
 *   int rc = my_msg_decode(&rx, &rx_args, wire, wire_len);
 *
 * -------------------------------------------------------------------------
 * Wire Format Example
 * -------------------------------------------------------------------------
 *
 * TLV field shape:
 *   [tag][varint_len][payload bytes...]
 *
 * Example message fields:
 *   temperature (tag=1, VARINT) = 300
 *   voltage     (tag=2, FLOAT)  = 3.3f
 *   note        (tag=3, BYTES_PAYLOAD) = "OK"
 *   child       (tag=4, TLV_MESSAGE) where child_value(tag=1)=7
 *
 * One possible wire encoding (hex):
 *   [01][02][ac][02] [02][04][40][53][33][33] [03][02][4f][4b] [04][03][01][01][07]
 *
 * Breakdown:
 *   [01][02][ac][02]
 *      tag=1, len=2, VARINT payload for 300
 *   [02][04][40][53][33][33]
 *      tag=2, len=4, FLOAT payload for 3.3
 *   [03][02][4f][4b]
 *      tag=3, len=2, BYTES payload "OK"
 *   [04][03][01][01][07]
 *      tag=4, len=3, nested TLV payload:
 *      [01][01][07] => child_value(tag=1), len=1, value=7
 */

#ifndef TLV_H
#define TLV_H

#include <tlv_internal.h>

/* -------------------------------------------------------------------------
 * TLV encode/decode functions
 * -------------------------------------------------------------------------
 *
 * These callback types match the generated functions emitted by:
 *   - TLV_MESSAGE_DEFINE_ENCODER(prefix, FIELDLIST)
 *   - TLV_MESSAGE_DEFINE_DECODER(prefix, FIELDLIST)
 *
 * For a message prefix `my_msg`, the generated encoder/decoder functions are:
 *   - my_msg_encode(const my_msg_t *frame, uint8_t *buf, int buf_len)
 *   - my_msg_decode(my_msg_t *frame, const my_msg_decoder_args_t *args,
 *                   const uint8_t *buf, int buf_len)
 *
 * _tlv_message_encoder_fn:
 *   - msg: pointer to a concrete <prefix>_t message struct to encode
 *   - buf/buf_len: destination for encoded payload
 *   - return: number of payload bytes written, or errorno on failure
 *
 * _tlv_message_decoder_fn:
 *   - msg: pointer to a concrete <prefix>_t message struct where decoded fields will be written
 *   - args: pointer to a concrete <prefix>_decoder_args_t, which contains all information the decoder needs
 *   - buf/buf_len: encoded nested payload to decode
 *   - return: number of bytes decoded, or errorno on failure
 */
//typedef int (*_tlv_message_encoder_fn)(const void *msg, uint8_t *buf, int buf_len);
//typedef int (*_tlv_message_decoder_fn)(void *msg, const void *args_ptr, const uint8_t *buf, int buf_len);


/* -------------------------------------------------------------------------
 * TLV_MESSAGE_DECLARE(prefix, FIELDLIST)
 * -------------------------------------------------------------------------
 * Declares all types and function prototypes for a TLV message.
 * Expands to:
 *   - <prefix>_tag_t enum of tag constants
 *   - <prefix>_MAX_WIRE_SIZE constant for buffer sizing
 *   - <prefix>_t struct containing the message fields
 *   - <prefix>_decoder_args_t struct for decode-time configuration
 *   - <prefix>_encode() function prototype
 *   - <prefix>_decode() function prototype
 * Use once per message definition, typically in a .h file.
 */
#define TLV_MESSAGE_DECLARE(prefix, FIELDLIST) \
	_TLV_MESSAGE_DECLARE(prefix, FIELDLIST)

/* -------------------------------------------------------------------------
 * TLV_MESSAGE_DEFINE_ENCODER(prefix, FIELDLIST)
 * -------------------------------------------------------------------------
 * Generates the encoder function body for <prefix>_encode().
 * Must be used after TLV_MESSAGE_DECLARE().
 * Returns the number of bytes written on success, or negative errno on failure.
 * Typically placed alongside TLV_MESSAGE_DEFINE_DECODER() in a .c file.
 */
#define TLV_MESSAGE_DEFINE_ENCODER(prefix, FIELDLIST) \
	_TLV_MESSAGE_DEFINE_ENCODER(prefix, FIELDLIST)

/* -------------------------------------------------------------------------
 * TLV_MESSAGE_DEFINE_DECODER(prefix, FIELDLIST)
 * -------------------------------------------------------------------------
 * Generates the decoder function body for <prefix>_decode().
 * Must be used after TLV_MESSAGE_DECLARE().
 * Takes a const pointer to <prefix>_decoder_args_t, which contains
 * buffer pointers and decoder configuration for all fields.
 * Returns 0 on success, or negative errno on failure.
 * Typically placed alongside TLV_MESSAGE_DEFINE_ENCODER() in a .c file.
 */
#define TLV_MESSAGE_DEFINE_DECODER(prefix, FIELDLIST) \
	_TLV_MESSAGE_DEFINE_DECODER(prefix, FIELDLIST)

/* -------------------------------------------------------------------------
 * TLV_STRUCT_INIT(prefix, FIELDLIST)
 * -------------------------------------------------------------------------
 * Produces a zero-initialized <prefix>_t struct literal.
 * Useful for declaring or initializing structs outside of the macro definitions.
 * Returns a compound literal, so it can be used inline in assignments.
 * Example: my_msg_t msg = TLV_STRUCT_INIT(my_msg, MY_MSG_FIELDLIST);
 */
#define TLV_STRUCT_INIT(prefix, FIELDLIST) \
	_TLV_STRUCT_INIT(prefix, FIELDLIST)

#endif /* TLV_H */
