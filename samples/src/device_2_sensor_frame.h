/**
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef DEVICE_2_SENSOR_FRAME_H
#define DEVICE_2_SENSOR_FRAME_H

#include <zephyr-shared/lib/tlv.h>

#define DEVICE_2_SENSOR_FRAME_FIELDLIST(X, a) \
    X(a, die_temp, 1, VARINT)                \
    X(a, board_temp0, 2, VARINT)             \
    X(a, board_temp1, 3, VARINT)             \
    X(a, vac24_volt, 6, VARINT)              \
    X(a, vac24_cur, 7, VARINT)               \
    X(a, extra_field, 8, VARINT)

TLV_MESSAGE_DECLARE(device_2_sensor_frame, DEVICE_2_SENSOR_FRAME_FIELDLIST)

#endif
