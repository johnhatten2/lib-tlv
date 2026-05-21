/**
 * SPDX-License-Identifier: Apache-2.0
 *
 * Name:        tlv_internal.h
 * Description: Internal TLV helpers and generation macros for library internals.
 * Usage:       Refer to zephyr-shared/include/zephyr-shared/lib/tlv.h for the public API
 */

#ifndef TLV_INTERNAL_H
#define TLV_INTERNAL_H

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* -------------------------------------------------------------------------
 * Internal helper prototypes
 * ------------------------------------------------------------------------- */

typedef int (*_tlv_message_encoder_fn)(const void *msg, uint8_t *buf, int buf_len);
typedef int (*_tlv_message_decoder_fn)(void *msg, const void *args_ptr, const uint8_t *buf,
                                       int buf_len);

int _tlv_encode_svarint32(uint8_t *buf, int buf_len, int32_t val);
int _tlv_encode_uvarint32(uint8_t *buf, int buf_len, uint32_t val);
int _tlv_encode_field_varint(bool has_value, int32_t value, uint8_t tag, uint8_t *buf, int buf_len);
int _tlv_encode_field_float(bool has_value, float value, uint8_t tag, uint8_t *buf, int buf_len);
int _tlv_encode_field_bytes_payload(const uint8_t *payload_ptr, uint16_t payload_len, uint8_t tag,
                                    uint8_t *buf, int buf_len);
int _tlv_decode_field_tlv_message(void **field, void *msg, const void *args_ptr,
                                  _tlv_message_decoder_fn decoder, const uint8_t *buf,
                                  uint32_t len);

int _tlv_decode_svarint32(const uint8_t *buf, int len, int32_t *out);
int _tlv_decode_uvarint32(const uint8_t *buf, int buf_len, uint32_t *out);
int _tlv_decode_field_varint(const uint8_t *buf, uint32_t len, int32_t *out, bool *has_value);
int _tlv_decode_field_float(const uint8_t *buf, uint32_t len, float *out, bool *has_value);
int _tlv_decode_field_bytes_payload(const uint8_t *buf, uint32_t len, uint8_t *dst,
                                    uint16_t dst_max_len, uint8_t **out_ptr, uint16_t *out_len);
int _tlv_encode_field_tlv_message(const void *msg, _tlv_message_encoder_fn encoder, uint8_t tag,
                                  uint8_t *buf, int buf_len);

/* -------------------------------------------------------------------------
 * Internal helper macros
 * ------------------------------------------------------------------------- */

#define _TLV_CAT2(a, b) a##b
#define _TLV_CAT(a, b)  _TLV_CAT2(a, b)

/* -------------------------------------------------------------------------
 * Tag generation
 * ------------------------------------------------------------------------- */

#define _TLV_TAG(a, field, tag, ...) a##_tag_##field = (tag),

/* -------------------------------------------------------------------------
 * Wire size generation
 * ------------------------------------------------------------------------- */

#define _TLV_TAG_WIRE_SIZE        1u
#define _TLV_LEN_MIN_WIRE_SIZE    1u
#define _TLV_LEN_MAX_WIRE_SIZE    3u
#define _TLV_VARINT_MAX_WIRE_SIZE 5u
#define _TLV_FLOAT_WIRE_SIZE      4u

#define _TLV_WIRE_SIZE_VARINT(a, field, tag, ...) \
    (_TLV_TAG_WIRE_SIZE + _TLV_LEN_MIN_WIRE_SIZE + _TLV_VARINT_MAX_WIRE_SIZE) +
#define _TLV_WIRE_SIZE_FLOAT(a, field, tag, ...) \
    (_TLV_TAG_WIRE_SIZE + _TLV_LEN_MIN_WIRE_SIZE + _TLV_FLOAT_WIRE_SIZE) +
#define _TLV_WIRE_SIZE_BYTES_PAYLOAD(a, field, tag, max_size, ...) \
    (_TLV_TAG_WIRE_SIZE + _TLV_LEN_MAX_WIRE_SIZE + (max_size)) +
#define _TLV_WIRE_SIZE_TLV_MESSAGE(a, field, tag, msg, ...) \
    (_TLV_TAG_WIRE_SIZE + _TLV_LEN_MAX_WIRE_SIZE + _TLV_CAT(msg, _MAX_WIRE_SIZE)) +

#define _TLV_WIRE_SIZE(a, field, tag, type, ...) _TLV_WIRE_SIZE_##type(a, field, tag, ##__VA_ARGS__)

/* -------------------------------------------------------------------------
 * struct generation
 * ------------------------------------------------------------------------- */

#define _TLV_STRUCT_VARINT(a, field, tag, ...) \
    bool has_##field;                          \
    int32_t field;

#define _TLV_STRUCT_FLOAT(a, field, tag, ...) \
    bool has_##field;                         \
    float field;

#define _TLV_STRUCT_BYTES_PAYLOAD(a, field, tag, ...) \
    uint8_t *field##_ptr;                             \
    uint16_t field##_len;

#define _TLV_STRUCT_TLV_MESSAGE(a, field, tag, msg, ...) _TLV_CAT(msg, _t) * field;

#define _TLV_STRUCT(a, field, tag, type, ...) _TLV_STRUCT_##type(a, field, tag, ##__VA_ARGS__)

/* -------------------------------------------------------------------------
 * Per-field zero initializers
 * ------------------------------------------------------------------------- */

#define _TLV_STRUCT_INIT_VARINT(a, field, tag, ...) .has_##field = false, .field = 0,

#define _TLV_STRUCT_INIT_FLOAT(a, field, tag, ...) .has_##field = false, .field = 0.0f,

#define _TLV_STRUCT_INIT_BYTES_PAYLOAD(a, field, tag, ...) .field##_ptr = NULL, .field##_len = 0,

#define _TLV_STRUCT_INIT_TLV_MESSAGE(a, field, tag, ...) .field = NULL,

#define _TLV_STRUCT_INIT_FIELD(a, field, tag, type, ...) \
    _TLV_STRUCT_INIT_##type(a, field, tag, ##__VA_ARGS__)

#define _TLV_STRUCT_INIT(prefix, FIELDLIST)  \
    (prefix##_t)                             \
    {                                        \
        FIELDLIST(_TLV_STRUCT_INIT_FIELD, _) \
    }

/* -------------------------------------------------------------------------
 * decoder args generation
 * ------------------------------------------------------------------------- */

#define _TLV_DECODER_ARGS_VARINT(a, field, tag, ...)

#define _TLV_DECODER_ARGS_FLOAT(a, field, tag, ...)

#define _TLV_DECODER_ARGS_BYTES_PAYLOAD(a, field, tag, ...) \
    uint8_t *field##_ptr;                                   \
    uint16_t field##_max_len;

#define _TLV_DECODER_ARGS_TLV_MESSAGE(a, field, tag, msg, ...) \
    _TLV_CAT(msg, _t) * field;                                 \
    const _TLV_CAT(msg, _decoder_args_t) * field##_args;

#define _TLV_DECODER_ARGS(a, field, tag, type, ...) \
    _TLV_DECODER_ARGS_##type(a, field, tag, ##__VA_ARGS__)

/* -------------------------------------------------------------------------
 * Per-field encode helpers
 * Expanded inside a function body; reference locals idx, buf, buf_len.
 * ------------------------------------------------------------------------- */

#define _TLV_ENCODE_FIELD_VARINT(a, field, tag, ...)                                            \
    ret = _tlv_encode_field_varint(frame->has_##field, frame->field, (uint8_t)(tag), &buf[idx], \
                                   buf_len - idx);

#define _TLV_ENCODE_FIELD_FLOAT(a, field, tag, ...)                                            \
    ret = _tlv_encode_field_float(frame->has_##field, frame->field, (uint8_t)(tag), &buf[idx], \
                                  buf_len - idx);

#define _TLV_ENCODE_FIELD_BYTES_PAYLOAD(a, field, tag, ...)                                       \
    ret = _tlv_encode_field_bytes_payload(frame->field##_ptr, frame->field##_len, (uint8_t)(tag), \
                                          &buf[idx], buf_len - idx);

#define _TLV_ENCODE_FIELD_TLV_MESSAGE(a, field, tag, msg, ...)                           \
    ret = _tlv_encode_field_tlv_message(frame->field,                                    \
                                        (_tlv_message_encoder_fn)_TLV_CAT(msg, _encode), \
                                        (uint8_t)(tag), &buf[idx], buf_len - idx);

#define _TLV_ENCODE_FIELD(a, field, tag, type, ...)                     \
    _TLV_ENCODE_FIELD_##type(a, field, tag, ##__VA_ARGS__) if (ret < 0) \
    {                                                                   \
        return ret;                                                     \
    }                                                                   \
    idx += ret;

/* -------------------------------------------------------------------------
 * Per-field decode helpers
 * Expanded inside a function body; reference locals idx, buf, buf_len.
 * _TLV_DECODE_FIELD is expanded inside a switch(tag) body.
 * ------------------------------------------------------------------------- */

#define _TLV_DECODE_FIELD_VARINT(a, field, tag, ...)                                        \
    case (tag):                                                                             \
        ret = _tlv_decode_field_varint(&buf[idx], len, &frame->field, &frame->has_##field); \
        break;

#define _TLV_DECODE_FIELD_FLOAT(a, field, tag, ...)                                        \
    case (tag):                                                                            \
        ret = _tlv_decode_field_float(&buf[idx], len, &frame->field, &frame->has_##field); \
        break;

#define _TLV_DECODE_FIELD_BYTES_PAYLOAD(a, field, tag, ...)                               \
    case (tag):                                                                           \
        ret = _tlv_decode_field_bytes_payload(&buf[idx], len, args->field##_ptr,          \
                                              args->field##_max_len, &frame->field##_ptr, \
                                              &frame->field##_len);                       \
        break;

#define _TLV_DECODE_FIELD_TLV_MESSAGE(a, field, tag, msg, ...)                               \
    case (tag):                                                                              \
        ret = _tlv_decode_field_tlv_message((void **)&frame->field, args->field,             \
                                            args->field##_args,                              \
                                            (_tlv_message_decoder_fn)_TLV_CAT(msg, _decode), \
                                            &buf[idx], len);                                 \
        break;

#define _TLV_DECODE_FIELD(a, field, tag, type, ...) \
    _TLV_DECODE_FIELD_##type(a, field, tag, ##__VA_ARGS__)

/* -------------------------------------------------------------------------
 * Code generation macros
 * ------------------------------------------------------------------------- */

/* clang-format off */
#define _TLV_MESSAGE_DECLARE(prefix, FIELDLIST)                            \
typedef enum {                                                             \
    FIELDLIST(_TLV_TAG, prefix)                                            \
} prefix##_tag_t;                                                          \
                                                                           \
enum {                                                                     \
    prefix##_MAX_WIRE_SIZE = (FIELDLIST(_TLV_WIRE_SIZE, _) 0u)             \
};                                                                         \
                                                                           \
typedef struct {                                                           \
    FIELDLIST(_TLV_STRUCT, _)                                              \
} prefix##_t;                                                              \
                                                                           \
typedef struct {                                                           \
    uint8_t _reserved;                                                     \
    FIELDLIST(_TLV_DECODER_ARGS, _)                                        \
} prefix##_decoder_args_t;                                                 \
                                                                           \
int prefix##_encode(const prefix##_t *frame,                               \
                                  uint8_t *buf, int buf_len);              \
                                                                           \
int prefix##_decode(prefix##_t *frame,                                     \
                                  const prefix##_decoder_args_t *args,     \
                                  const uint8_t *buf, int buf_len);

#define _TLV_MESSAGE_DEFINE_ENCODER(prefix, FIELDLIST)                     \
int prefix##_encode(const prefix##_t *frame,                               \
                                  uint8_t *buf, int buf_len)               \
{                                                                          \
    if (buf == NULL || frame == NULL || buf_len < 0) { return -EINVAL; }   \
    int idx = 0;                                                           \
    int ret;                                                               \
    FIELDLIST(_TLV_ENCODE_FIELD, _)                                        \
    return idx;                                                            \
}

#define _TLV_MESSAGE_DEFINE_DECODER(prefix, FIELDLIST)                     \
int prefix##_decode(prefix##_t *frame,                                     \
                                  const prefix##_decoder_args_t *args,     \
                                  const uint8_t *buf, int buf_len)         \
{                                                                          \
    if (frame == NULL || args == NULL || buf == NULL || buf_len < 0) { return -EINVAL; } \
    *frame = _TLV_STRUCT_INIT(prefix, FIELDLIST);                          \
    int idx = 0;                                                           \
    while (idx < buf_len) {                                                \
        uint8_t tag = buf[idx++];                                          \
        uint32_t len;                                                      \
        int ret;                                                           \
        int _lbytes = _tlv_decode_uvarint32(&buf[idx], buf_len - idx, &len); \
        if (_lbytes < 0 || _lbytes > _TLV_LEN_MAX_WIRE_SIZE) { return -EINVAL; } \
        idx += _lbytes;                                                    \
        if (len > (uint32_t)(buf_len - idx)) { return -EINVAL; }           \
        switch (tag) {                                                     \
            FIELDLIST(_TLV_DECODE_FIELD, _)                                \
            default:                                                       \
                /* Unknown tag fallback: decode LEN as varint + payload */ \
                ret = (int)len;                                            \
                break;                                                     \
        }                                                                  \
        if (ret < 0) { return ret; }                                        \
        idx += ret;                                                        \
    }                                                                      \
    return idx;                                                              \
}

/* clang-format on */

#endif /* TLV_INTERNAL_H */
