# lib-tlv

Custom TLV library (Tag-Len-Value)

This is inspired by nanopb which is a c implementation of Google's protobufs : https://github.com/nanopb/nanopb

Key features :
- TLV frames are defined in a X-macro in a header file. The header file also contains a single macro used to generate all the structs and function prototypes used to decode and encode the TLV frame. 
- The encoder and the decoder are declared in a c source file using a macro. They are separate because in real scenario, you rarely need both.
- All fields have explicit presence, which can be used to ignore a field when decoding, or report which fields are present when decoding. The decoder is also able to ignore unknown fields. This allows 2 endpoints to be able to communicate even if the don't even the same version of the TLV message.
- The following fields are defined : VARINT, FLOAT, BYTES_PAYLOAD, TLV_MESSAGE (acts like embedded structs). Adding new field types is possible, you create a variant to tweak how the memory is managed, or define only the encoder or decoder.
- This repo is under a zephyr module because that's how I originally implemented it. Only the tests and samples depends on Zephyr.

# Usage

Add this repo to a Zephyr application's west.yaml
```
  - name: lib-tlv
    url: https://github.com/johnhatten2/lib-tlv
    revision: main
    path: modules/lib-tlv
```

Fetch the submodule
```
west update
```

Build and run the unit tests
```
west build -p -b native_sim lib-tlv/samples
```

Build and run the sample
```
west build -p -b native_sim lib-tlv/samples
```

Sample output :
```
*** Booting Zephyr OS build v4.1.0-50-g685ca5662b5d ***

Device 1 written fields:
  die_temp (tag 1) = 31
  board_temp0 (tag 2) = 33
  board_temp1 (tag 3) = 34
  psupply_min (tag 4) = 220
  psupply_max (tag 5) = 243

device_1 raw frame:
[01][01][1f]  [02][01][21]  [03][01][22]  [04][02][dc 01]  [05][02][f3 01]

Master received fields:
  die_temp (tag 1) = 31
  board_temp0 (tag 2) = 33
  board_temp1 (tag 3) = 34
  psupply_min (tag 4) = 220
  psupply_max (tag 5) = 243
  vac24_volt (tag 6) = absent
  vac24_cur (tag 7) = absent

Device 2 written fields:
  die_temp (tag 1) = 44
  board_temp0 (tag 2) = 45
  board_temp1 (tag 3) = 46
  vac24_volt (tag 6) = 241
  vac24_cur (tag 7) = 8
  extra_field (tag 8) = 999

device_2 raw frame:
[01][01][2c]  [02][01][2d]  [03][01][2e]  [06][02][f1 01]  [07][01][08]  [08][02][e7 07]

Master received fields:
  die_temp (tag 1) = 44
  board_temp0 (tag 2) = 45
  board_temp1 (tag 3) = 46
  psupply_min (tag 4) = absent
  psupply_max (tag 5) = absent
  vac24_volt (tag 6) = 241
  vac24_cur (tag 7) = 8
```