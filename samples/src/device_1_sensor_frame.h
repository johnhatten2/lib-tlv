/**
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef DEVICE_1_SENSOR_FRAME_H
#define DEVICE_1_SENSOR_FRAME_H

#include <zephyr-shared/lib/tlv.h>

#define DEVICE_1_SENSOR_FRAME_FIELDLIST(X, a) \
    X(a, die_temp, 1, VARINT)                \
    X(a, board_temp0, 2, VARINT)             \
    X(a, board_temp1, 3, VARINT)             \
    X(a, psupply_min, 4, VARINT)             \
    X(a, psupply_max, 5, VARINT)

TLV_MESSAGE_DECLARE(device_1_sensor_frame, DEVICE_1_SENSOR_FRAME_FIELDLIST)

#endif
