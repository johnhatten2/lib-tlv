/**
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef MASTER_SENSOR_FRAME_H
#define MASTER_SENSOR_FRAME_H

#include <zephyr-shared/lib/tlv.h>

#define MASTER_SENSOR_FRAME_FIELDLIST(X, a) \
    X(a, die_temp, 1, VARINT)              \
    X(a, board_temp0, 2, VARINT)           \
    X(a, board_temp1, 3, VARINT)           \
    X(a, psupply_min, 4, VARINT)           \
    X(a, psupply_max, 5, VARINT)           \
    X(a, vac24_volt, 6, VARINT)            \
    X(a, vac24_cur, 7, VARINT)

TLV_MESSAGE_DECLARE(master_sensor_frame, MASTER_SENSOR_FRAME_FIELDLIST)

#endif
