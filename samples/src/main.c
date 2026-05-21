/**
 * SPDX-License-Identifier: Apache-2.0
 *
 * Name:        main.c
 * Description: TLV sample app with 3 compatible sensor frame variants.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <stdbool.h>
#include <stdint.h>

#include "master_sensor_frame.h"
#include "device_1_sensor_frame.h"
#include "device_2_sensor_frame.h"

TLV_MESSAGE_DEFINE_DECODER(master_sensor_frame, MASTER_SENSOR_FRAME_FIELDLIST)
TLV_MESSAGE_DEFINE_ENCODER(device_1_sensor_frame, DEVICE_1_SENSOR_FRAME_FIELDLIST)
TLV_MESSAGE_DEFINE_ENCODER(device_2_sensor_frame, DEVICE_2_SENSOR_FRAME_FIELDLIST)

static void print_field(const char *field_name, int tag, int32_t value, bool has)
{
    if (has) {
        printk("  %s (tag %d) = %d\n", field_name, tag, value);
    } else {
        printk("  %s (tag %d) = absent\n", field_name, tag);
    }
}

static void device_1_sensor_frame_send(uint8_t *wire, int *wire_len)
{
    device_1_sensor_frame_t d1 = TLV_STRUCT_INIT(device_1_sensor_frame, DEVICE_1_SENSOR_FRAME_FIELDLIST);
    d1.has_die_temp = true;
    d1.die_temp = 31;
    d1.has_board_temp0 = true;
    d1.board_temp0 = 33;
    d1.has_board_temp1 = true;
    d1.board_temp1 = 34;
    d1.has_psupply_min = true;
    d1.psupply_min = 220;
    d1.has_psupply_max = true;
    d1.psupply_max = 243;

    printk("\nDevice 1 written fields:\n");
    print_field("die_temp", device_1_sensor_frame_tag_die_temp, d1.die_temp, d1.has_die_temp);
    print_field("board_temp0", device_1_sensor_frame_tag_board_temp0, d1.board_temp0, d1.has_board_temp0);
    print_field("board_temp1", device_1_sensor_frame_tag_board_temp1, d1.board_temp1, d1.has_board_temp1);
    print_field("psupply_min", device_1_sensor_frame_tag_psupply_min, d1.psupply_min, d1.has_psupply_min);
    print_field("psupply_max", device_1_sensor_frame_tag_psupply_max, d1.psupply_max, d1.has_psupply_max);

    *wire_len = device_1_sensor_frame_encode(&d1, wire, *wire_len);
    if (*wire_len < 0) {
        printk("device_1 encode failed: %d\n", *wire_len);
    }
}

static void device_2_sensor_frame_send(uint8_t *wire, int *wire_len)
{
    device_2_sensor_frame_t d2 = TLV_STRUCT_INIT(device_2_sensor_frame, DEVICE_2_SENSOR_FRAME_FIELDLIST);
    d2.has_die_temp = true;
    d2.die_temp = 44;
    d2.has_board_temp0 = true;
    d2.board_temp0 = 45;
    d2.has_board_temp1 = true;
    d2.board_temp1 = 46;
    d2.has_vac24_volt = true;
    d2.vac24_volt = 241;
    d2.has_vac24_cur = true;
    d2.vac24_cur = 8;
    d2.has_extra_field = true;
    d2.extra_field = 999;

    printk("\nDevice 2 written fields:\n");
    print_field("die_temp", device_2_sensor_frame_tag_die_temp, d2.die_temp, d2.has_die_temp);
    print_field("board_temp0", device_2_sensor_frame_tag_board_temp0, d2.board_temp0, d2.has_board_temp0);
    print_field("board_temp1", device_2_sensor_frame_tag_board_temp1, d2.board_temp1, d2.has_board_temp1);
    print_field("vac24_volt", device_2_sensor_frame_tag_vac24_volt, d2.vac24_volt, d2.has_vac24_volt);
    print_field("vac24_cur", device_2_sensor_frame_tag_vac24_cur, d2.vac24_cur, d2.has_vac24_cur);
    print_field("extra_field", device_2_sensor_frame_tag_extra_field, d2.extra_field, d2.has_extra_field);

    *wire_len = device_2_sensor_frame_encode(&d2, wire, *wire_len);
    if (*wire_len < 0) {
        printk("device_2 encode failed: %d\n", *wire_len);
    }
}

static void master_sensor_frame_receive(const uint8_t *wire, int wire_len)
{
    master_sensor_frame_t master_rx = { 0 };
    master_sensor_frame_decoder_args_t master_rx_args = { 0 };

    int err = master_sensor_frame_decode(&master_rx, &master_rx_args, wire, wire_len);
    if (err < 0) {
        printk("master decode failed: %d\n", err);
        return;
    }

    printk("\nMaster received fields:\n");
    print_field("die_temp", master_sensor_frame_tag_die_temp, master_rx.die_temp, master_rx.has_die_temp);
    print_field("board_temp0", master_sensor_frame_tag_board_temp0, master_rx.board_temp0, master_rx.has_board_temp0);
    print_field("board_temp1", master_sensor_frame_tag_board_temp1, master_rx.board_temp1, master_rx.has_board_temp1);
    print_field("psupply_min", master_sensor_frame_tag_psupply_min, master_rx.psupply_min, master_rx.has_psupply_min);
    print_field("psupply_max", master_sensor_frame_tag_psupply_max, master_rx.psupply_max, master_rx.has_psupply_max);
    print_field("vac24_volt", master_sensor_frame_tag_vac24_volt, master_rx.vac24_volt, master_rx.has_vac24_volt);
    print_field("vac24_cur", master_sensor_frame_tag_vac24_cur, master_rx.vac24_cur, master_rx.has_vac24_cur);
}

static void raw_frame_print(const uint8_t *buf, int len)
{
    int i = 0;

    if (buf == NULL || len <= 0) {
        printk("<empty>\n");
        return;
    }

    while (i < len) {
        if (i + 1 > len) {
            printk("<invalid>");
            break;
        }

        uint8_t tag = buf[i++];
        uint32_t field_len = 0;
        int lbytes = _tlv_decode_uvarint32(&buf[i], len - i, &field_len);
        if (lbytes < 0) {
            printk("<invalid>");
            break;
        }

        if (i + lbytes + (int)field_len > len) {
            printk("<invalid>");
            break;
        }

        printk("[%02x][", tag);
        for (int j = 0; j < lbytes; j++) {
            printk("%02x", buf[i + j]);
            if (j + 1 < lbytes) {
                printk(" ");
            }
        }
        printk("][");
        i += lbytes;

        for (uint32_t j = 0; j < field_len; j++) {
            printk("%02x", buf[i + (int)j]);
            if (j + 1u < field_len) {
                printk(" ");
            }
        }
        printk("]");

        i += (int)field_len;
        if (i < len) {
            printk("  ");
        }
    }

    printk("\n");
}

void test_on_device_1(void)
{
    uint8_t wire_1[device_1_sensor_frame_MAX_WIRE_SIZE];
    int wire_1_len = sizeof(wire_1);

    device_1_sensor_frame_send(wire_1, &wire_1_len);
    printk("\ndevice_1 raw frame:\n");
    raw_frame_print(wire_1, wire_1_len);
    master_sensor_frame_receive(wire_1, wire_1_len);
}

void test_on_device_2(void)
{
    uint8_t wire_2[device_2_sensor_frame_MAX_WIRE_SIZE];
    int wire_2_len = sizeof(wire_2);

    device_2_sensor_frame_send(wire_2, &wire_2_len);
    printk("\ndevice_2 raw frame:\n");
    raw_frame_print(wire_2, wire_2_len);
    master_sensor_frame_receive(wire_2, wire_2_len);
}

int main(void)
{
    test_on_device_1();
    test_on_device_2();

    return 0;
}
