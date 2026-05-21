/**
 * SPDX-License-Identifier: Apache-2.0
 *
 * Name:        tlv_helpers.c
 * Description: TLV encoding and decoding helper implementation.
 * Usage:       Internal helper source for the TLV library.
 */

#include <tlv_internal.h>

int _tlv_encode_svarint32(uint8_t *buf, int buf_len, int32_t val)
{
    int out = 0;
    bool done = false;

    while (!done) {
        if (out >= buf_len) {
            return -ENOBUFS;
        }

        uint8_t byte = (uint8_t)(val & 0x7F);
        int32_t next = val >> 7;

        done = ((next == 0 && (byte & 0x40) == 0) ||
                (next == -1 && (byte & 0x40) != 0));
        if (!done) {
            byte |= 0x80u;
        }

        buf[out++] = byte;
        val = next;
    }

    return out;
}

int _tlv_encode_uvarint32(uint8_t *buf, int buf_len, uint32_t val)
{
    int out = 0;
    do {
        if (out >= buf_len) {
            return -ENOBUFS;
        }
        uint8_t b = (uint8_t)(val & 0x7Fu);
        val >>= 7;
        if (val != 0u) {
            b |= 0x80u;
        }
        buf[out++] = b;
    } while (val != 0u);

    return out;
}

int _tlv_encode_field_varint(bool has_value, int32_t value, uint8_t tag,
                             uint8_t *buf, int buf_len)
{
    if (!has_value) {
        return 0;
    }

    uint8_t vbuf[_TLV_VARINT_MAX_WIRE_SIZE];
    int vbytes = _tlv_encode_svarint32(vbuf, (int)sizeof(vbuf), value);
    if (vbytes < 0) {
        return vbytes;
    }

    uint8_t lbuf[_TLV_LEN_MAX_WIRE_SIZE];
    int lbytes = _tlv_encode_uvarint32(lbuf, (int)sizeof(lbuf), (uint32_t)vbytes);
    if (lbytes < 0) {
        return lbytes;
    }

    if (1 + lbytes + vbytes > buf_len) {
        return -ENOBUFS;
    }

    int out = 0;
    buf[out++] = tag;
    (void)memcpy(&buf[out], lbuf, (size_t)lbytes);
    out += lbytes;
    (void)memcpy(&buf[out], vbuf, (size_t)vbytes);
    out += vbytes;
    return out;
}

int _tlv_encode_field_float(bool has_value, float value, uint8_t tag,
                            uint8_t *buf, int buf_len)
{
    if (!has_value) {
        return 0;
    }

    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));

    uint8_t payload[_TLV_FLOAT_WIRE_SIZE];
    payload[0] = (uint8_t)(bits >> 24);
    payload[1] = (uint8_t)(bits >> 16);
    payload[2] = (uint8_t)(bits >> 8);
    payload[3] = (uint8_t)bits;

    return _tlv_encode_field_bytes_payload(payload, _TLV_FLOAT_WIRE_SIZE,
                                           tag, buf, buf_len);
}

int _tlv_encode_field_bytes_payload(const uint8_t *payload_ptr, uint16_t payload_len,
                                    uint8_t tag, uint8_t *buf, int buf_len)
{
    if (payload_ptr == NULL || payload_len == 0u) {
        return 0;
    }

    uint8_t lbuf[_TLV_LEN_MAX_WIRE_SIZE];
    int lbytes = _tlv_encode_uvarint32(lbuf, (int)sizeof(lbuf), (uint32_t)payload_len);
    if (lbytes < 0) {
        return lbytes;
    }

    if (1 + lbytes + payload_len > buf_len) {
        return -ENOBUFS;
    }

    int out = 0;
    buf[out++] = tag;
    (void)memcpy(&buf[out], lbuf, (size_t)lbytes);
    out += lbytes;
    (void)memcpy(&buf[out], payload_ptr, payload_len);
    out += payload_len;
    return out;
}

int _tlv_encode_field_tlv_message(const void *msg, _tlv_message_encoder_fn encoder,
                                  uint8_t tag, uint8_t *buf, int buf_len)
{
    if (msg == NULL || encoder == NULL) {
        // We don't care about this field. Skip
        return 0;
    }

    buf[0] = tag;

    /*
     * Reserved max LEN bytes. The encoded data will be appended, then shifted into place
     * after we know the actual size of the nested message. There's no risk of overflowing
     * the buffer because _TLV_WIRE_SIZE_TLV_MESSAGE takes into account the worst case.
     */
    int out = _TLV_TAG_WIRE_SIZE + _TLV_LEN_MAX_WIRE_SIZE;
    if (out > buf_len) {
        return -ENOBUFS;
    }

    int _nested_len = encoder(msg, &buf[out], buf_len - out);
    if (_nested_len <= 0) {
        return _nested_len;
    }

    uint8_t _lbuf[_TLV_LEN_MAX_WIRE_SIZE];
    int _lbytes = _tlv_encode_uvarint32(_lbuf, (int)sizeof(_lbuf), (uint32_t)_nested_len);
    if (_lbytes < 0) {
        return _lbytes;
    }

    // Update real len
    (void)memcpy(&buf[_TLV_TAG_WIRE_SIZE], _lbuf, (size_t)_lbytes);
    out = _TLV_TAG_WIRE_SIZE + _lbytes;

    int offset = _TLV_LEN_MAX_WIRE_SIZE - _lbytes;
    if (offset != 0) {
        // Shift data back in place
        while (out < _TLV_TAG_WIRE_SIZE + _lbytes + _nested_len) {
            buf[out] = buf[out + offset];
            out++;
        }
    }

    return out;
}

int _tlv_decode_svarint32(const uint8_t *buf, int len, int32_t *out)
{
    int32_t value = 0;
    uint8_t shift = 0;

    if (len <= 0 || len > _TLV_VARINT_MAX_WIRE_SIZE) {
        return -EINVAL;
    }

    for (int i = 0; i < len; i++) {
        uint8_t byte = buf[i];
        value |= (int32_t)(byte & 0x7F) << shift;

        if ((byte & 0x80u) == 0u) {
            if (shift < 31 && (byte & 0x40u) != 0u) {
                value |= -((int32_t)1 << (shift + 7));
            }
            *out = value;
            return i + 1;
        }

        shift = (uint8_t)(shift + 7u);
    }

    return -EINVAL;
}

int _tlv_decode_uvarint32(const uint8_t *buf, int buf_len, uint32_t *out)
{
    uint32_t val = 0;
    uint8_t shift = 0;

    for (int i = 0; i < _TLV_VARINT_MAX_WIRE_SIZE; i++) {
        if (i >= buf_len) {
            return -ENOBUFS;
        }

        uint8_t b = buf[i];
        if (i == 4 && (b & 0xF0u) != 0u) {
            return -EINVAL;
        }

        val |= ((uint32_t)(b & 0x7Fu) << shift);

        if ((b & 0x80u) == 0u) {
            *out = val;
            return i + 1;
        }

        shift = (uint8_t)(shift + 7u);
    }

    return -EINVAL;
}

int _tlv_decode_field_varint(const uint8_t *buf, uint32_t len,
                             int32_t *out, bool *has_value)
{
    if (len == 0u || len > _TLV_VARINT_MAX_WIRE_SIZE) {
        return -EINVAL;
    }
    int ret = _tlv_decode_svarint32(buf, (int)len, out);
    if (ret < 0) {
        return ret;
    }
    *has_value = true;
    return (int)len;
}

int _tlv_decode_field_float(const uint8_t *buf, uint32_t len,
                            float *out, bool *has_value)
{
    if (len != _TLV_FLOAT_WIRE_SIZE) {
        return -EINVAL;
    }

    uint32_t bits = ((uint32_t)buf[0] << 24) |
                    ((uint32_t)buf[1] << 16) |
                    ((uint32_t)buf[2] << 8) |
                    ((uint32_t)buf[3]);
    memcpy(out, &bits, sizeof(*out));
    *has_value = true;
    return (int)len;
}

int _tlv_decode_field_bytes_payload(const uint8_t *buf, uint32_t len,
                                    uint8_t *dst, uint16_t dst_max_len,
                                    uint8_t **out_ptr, uint16_t *out_len)
{
    if (dst == NULL) {
        return (int)len;
    }
    if (dst_max_len < len) {
        return -EINVAL;
    }
    (void)memcpy(dst, buf, (size_t)len);
    if (out_ptr != NULL) {
        *out_ptr = dst;
    }
    if (out_len != NULL) {
        *out_len = (uint16_t)len;
    }
    return (int)len;
}

int _tlv_decode_field_tlv_message(void **field, void *msg, const void *args_ptr,
                                  _tlv_message_decoder_fn decoder, const uint8_t *buf,
                                  uint32_t len)
{
    if (msg == NULL) {
        // Skips this field silently
        return (int)len;
    }

    if (decoder == NULL || field == NULL) {
        return -EINVAL;
    }

    *field = msg;
    return decoder(msg, args_ptr, buf, (int)len);
}
