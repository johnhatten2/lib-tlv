#!/usr/bin/env bash
set -euo pipefail

# ---------------------------------------------------------------------------
# tlv_expand.sh – expand TLV_MESSAGE_DECLARE in a header to show all three
# generated macro expansions (DECLARE, DEFINE_ENCODER, DEFINE_DECODER).
#
# Finds the single TLV_MESSAGE_DECLARE(prefix, FIELDLIST) call in the input
# file and writes annotated expansion blocks for all three macros to stdout,
# formatted with clang-format.
#
# Strategy ("the cheat"):
#   1. Locate TLV_MESSAGE_DECLARE, save its line number, prefix, and FIELDLIST.
#   2. Create a stripped copy of the input (DECLARE line removed).
#   3. For each of the three macros, create a synthetic .h file that includes
#      the stripped copy and calls the macro between unique typedef markers.
#   4. Preprocess each synthetic file; extract lines between the markers.
#   5. Replace the original DECLARE line with three annotated expansion blocks.
# ---------------------------------------------------------------------------

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# lib/tlv/scripts -> lib/tlv -> lib -> zephyr-shared
TLV_LIB_INCLUDE="$SCRIPT_DIR/../include"           # lib/tlv/include
ZEPHYR_SHARED_INCLUDE="$SCRIPT_DIR/../../../include" # zephyr-shared/include

usage() {
    echo "Usage: $0 <input-file>" >&2
}

input=""
cpp_bin="${CPP:-gcc}"

while [[ $# -gt 0 ]]; do
    case "$1" in
        -h|--help) usage; exit 0 ;;
        -*) echo "Error: unknown option: $1" >&2; usage; exit 1 ;;
        *)
            if [[ -z "$input" ]]; then
                input="$1"
            else
                echo "Error: too many positional arguments" >&2; usage; exit 1
            fi
            ;;
    esac
    shift
done

if [[ -z "$input" ]]; then usage; exit 1; fi
if [[ ! -f "$input" ]]; then echo "Error: input file not found: $input" >&2; exit 1; fi

input_abs="$(readlink -f "$input")"
input_dir="$(dirname "$input_abs")"

# ---------------------------------------------------------------------------
# Locate TLV_MESSAGE_DECLARE and extract prefix + FIELDLIST macro name.
# ---------------------------------------------------------------------------
declare_lineno="$(grep -nE '^[[:space:]]*TLV_MESSAGE_DECLARE[[:space:]]*\(' "$input_abs" \
    | head -1 | cut -d: -f1)"
if [[ -z "$declare_lineno" ]]; then
    echo "Error: no TLV_MESSAGE_DECLARE found in: $input_abs" >&2
    exit 1
fi
declare_text="$(sed -n "${declare_lineno}p" "$input_abs")"
prefix="$(echo "$declare_text" \
    | sed -E 's/^[[:space:]]*TLV_MESSAGE_DECLARE[[:space:]]*\(([[:alnum:]_]+)[[:space:]]*,.*/\1/')"
fieldlist="$(echo "$declare_text" \
    | sed -E 's/^[[:space:]]*TLV_MESSAGE_DECLARE[[:space:]]*\([^,]+,[[:space:]]*([[:alnum:]_]+)[[:space:]]*\).*/\1/')"
if [[ -z "$prefix" || -z "$fieldlist" ]]; then
    echo "Error: could not parse TLV_MESSAGE_DECLARE params from: $declare_text" >&2
    exit 1
fi
echo "Found: TLV_MESSAGE_DECLARE($prefix, $fieldlist) at line $declare_lineno" >&2

# ---------------------------------------------------------------------------
# Build a stripped copy: identical to input but with the DECLARE line removed.
# The three synthetic wrappers each include this stripped copy so the FIELDLIST
# and dependency includes (e.g. sensor_item.h) are all available, but the
# DECLARE call itself only appears inside each wrapper's marker brackets.
# ---------------------------------------------------------------------------
tmp_dir="$(mktemp -d)"
trap 'rm -rf "$tmp_dir"' EXIT

stripped="$tmp_dir/stripped.h"
awk "NR != $declare_lineno" "$input_abs" > "$stripped"

CPP_FLAGS=(-E -P
    -I"$input_dir"
    -I"$tmp_dir"
    -I"$TLV_LIB_INCLUDE"
    -I"$ZEPHYR_SHARED_INCLUDE"
)

# ---------------------------------------------------------------------------
# expand_macro <MACRO_NAME>
#   Creates a synthetic .h that includes the stripped input, then calls
#   MACRO_NAME(prefix, fieldlist) between a pair of unique typedef markers.
#   The markers survive CPP unchanged; awk extracts the lines between them.
# ---------------------------------------------------------------------------
expand_macro() {
    local macro_name="$1"
    local syn="$tmp_dir/syn_${macro_name}.h"
    local out="$tmp_dir/out_${macro_name}.h"
    local err="$tmp_dir/err_${macro_name}.txt"

    cat > "$syn" <<EOF
#include "$stripped"
typedef int _tlv_expand_s_;
${macro_name}(${prefix}, ${fieldlist})
typedef int _tlv_expand_e_;
EOF

    if ! "$cpp_bin" "${CPP_FLAGS[@]}" "$syn" > "$out" 2>"$err"; then
        echo "Error: preprocessor failed for $macro_name" >&2
        cat "$err" >&2
        exit 2
    fi

    awk '/typedef int _tlv_expand_s_/{found=1;next}
         /typedef int _tlv_expand_e_/{found=0;next}
         found{print}' "$out"
}

# ---------------------------------------------------------------------------
# Expand all three macros.
# ---------------------------------------------------------------------------
declare_block="$(expand_macro TLV_MESSAGE_DECLARE)"
encoder_block="$(expand_macro TLV_MESSAGE_DEFINE_ENCODER)"
decoder_block="$(expand_macro TLV_MESSAGE_DEFINE_DECODER)"

if [[ -z "$declare_block" || -z "$encoder_block" || -z "$decoder_block" ]]; then
    echo "Error: one or more macro expansions produced empty output" >&2
    echo "  hint: check include paths and that the FIELDLIST macro is defined" >&2
    exit 2
fi

if ! command -v clang-format >/dev/null 2>&1; then
    echo "Error: clang-format not found in PATH" >&2
    exit 3
fi

# ---------------------------------------------------------------------------
# Assemble replacement block, splice into a temp file, format, emit to stdout.
# ---------------------------------------------------------------------------
result_file="$tmp_dir/result.h"
{
    head -n $((declare_lineno - 1)) "$input_abs"
    printf '// TLV_MESSAGE_DECLARE(%s, %s) expands to :\n' "$prefix" "$fieldlist"
    printf '%s\n' "$declare_block"
    printf '// TLV_MESSAGE_DECLARE(%s, %s) expansion stopped\n\n' "$prefix" "$fieldlist"
    printf '// TLV_MESSAGE_DEFINE_ENCODER(%s, %s) expands to :\n' "$prefix" "$fieldlist"
    printf '%s\n' "$encoder_block"
    printf '// TLV_MESSAGE_DEFINE_ENCODER(%s, %s) expansion stopped\n\n' "$prefix" "$fieldlist"
    printf '// TLV_MESSAGE_DEFINE_DECODER(%s, %s) expands to :\n' "$prefix" "$fieldlist"
    printf '%s\n' "$decoder_block"
    printf '// TLV_MESSAGE_DEFINE_DECODER(%s, %s) expansion stopped\n' "$prefix" "$fieldlist"
    tail -n +$((declare_lineno + 1)) "$input_abs"
} > "$result_file"

clang-format "$result_file"
