#include "huffman_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_error(HuffStatus* status_out,
                      char err_buf[256],
                      HuffStatus code,
                      const char* detail) {
    *status_out = code;
    if (detail && detail[0] != '\0') {
        snprintf(err_buf, 256, "%s: %s", huff_status_string(code), detail);
    } else {
        snprintf(err_buf, 256, "%s", huff_status_string(code));
    }
}

HuffStatus huff_compress_buffer(const uint8_t* input,
                                size_t input_len,
                                HuffCompressionResult* out_result) {
    if (!out_result) return HUFF_ERR_NULL_POINTER;
    memset(out_result, 0, sizeof(HuffCompressionResult));

    if (input_len > 0 && !input) {
        set_error(&out_result->status, out_result->error_message,
                  HUFF_ERR_NULL_POINTER, "input buffer is NULL with non-zero length");
        return out_result->status;
    }

    if (input_len > SIZE_MAX / 8) {
        set_error(&out_result->status, out_result->error_message,
                  HUFF_ERR_OVERFLOW, "input size in bits overflows size_t");
        return out_result->status;
    }

    out_result->input_byte_count = input_len;
    out_result->original_size_bits = input_len * 8;

    HuffStatus st = huff_count_frequencies(input, input_len, out_result->frequencies);
    if (st != HUFF_OK) {
        set_error(&out_result->status, out_result->error_message, st, "frequency count failed");
        return st;
    }

    st = huff_build_tree_and_codes(out_result);
    if (st != HUFF_OK) {
        set_error(&out_result->status, out_result->error_message, st, "tree construction failed");
        huff_compression_result_free(out_result);
        out_result->status = st;
        return st;
    }

    if (input_len == 0) {
        out_result->bitstring = (char*)calloc(1, 1);
        if (!out_result->bitstring) {
            huff_compression_result_free(out_result);
            set_error(&out_result->status, out_result->error_message,
                      HUFF_ERR_OUT_OF_MEMORY, "bitstring allocation failed");
            return HUFF_ERR_OUT_OF_MEMORY;
        }
        out_result->status = HUFF_OK;
        return HUFF_OK;
    }

    /* Lookup table for fast O(1) encoding */
    const HuffCodeEntry* code_map[256];
    memset(code_map, 0, sizeof(code_map));
    for (size_t i = 0; i < out_result->code_table_len; ++i) {
        code_map[out_result->code_table[i].symbol] = &out_result->code_table[i];
    }

    /* Compute exact total bit count with overflow protection */
    size_t total_bits = 0;
    for (size_t i = 0; i < out_result->code_table_len; ++i) {
        const HuffCodeEntry* e = &out_result->code_table[i];
        if (e->frequency > SIZE_MAX / e->code_length) {
            huff_compression_result_free(out_result);
            set_error(&out_result->status, out_result->error_message,
                      HUFF_ERR_OVERFLOW, "encoded bit length overflows size_t");
            return HUFF_ERR_OVERFLOW;
        }
        size_t contrib = (size_t)e->frequency * e->code_length;
        if (total_bits > SIZE_MAX - contrib) {
            huff_compression_result_free(out_result);
            set_error(&out_result->status, out_result->error_message,
                      HUFF_ERR_OVERFLOW, "total bit count overflows size_t");
            return HUFF_ERR_OVERFLOW;
        }
        total_bits += contrib;
    }

    size_t packed_count = (total_bits + 7) / 8;
    out_result->bitstring = (char*)malloc(total_bits + 1);
    out_result->packed_bytes = (uint8_t*)calloc(packed_count > 0 ? packed_count : 1, 1);
    if (!out_result->bitstring || !out_result->packed_bytes) {
        huff_compression_result_free(out_result);
        set_error(&out_result->status, out_result->error_message,
                  HUFF_ERR_OUT_OF_MEMORY, "encoded buffer allocation failed");
        return HUFF_ERR_OUT_OF_MEMORY;
    }

    size_t bit_pos = 0;
    for (size_t i = 0; i < input_len; ++i) {
        const HuffCodeEntry* entry = code_map[input[i]];
        if (!entry) {
            huff_compression_result_free(out_result);
            set_error(&out_result->status, out_result->error_message,
                      HUFF_ERR_INVALID_PATH, "missing codebook entry for input byte");
            return HUFF_ERR_INVALID_PATH;
        }
        for (size_t b = 0; b < entry->code_length; ++b) {
            char bit_ch = entry->code[b];
            out_result->bitstring[bit_pos] = bit_ch;
            if (bit_ch == '1') {
                size_t byte_idx = bit_pos / 8;
                unsigned int shift = 7U - (unsigned int)(bit_pos % 8);
                out_result->packed_bytes[byte_idx] |= (uint8_t)(1U << shift);
            }
            bit_pos++;
        }
    }
    out_result->bitstring[bit_pos] = '\0';

    out_result->encoded_bit_count = total_bits;
    out_result->encoded_payload_bits = total_bits;
    out_result->packed_byte_count = packed_count;
    out_result->valid_bits_last_byte =
        (total_bits == 0) ? 0 : (uint8_t)((total_bits % 8 == 0) ? 8 : (total_bits % 8));

    /* Estimated container metadata overhead: 4B magic + 8B original_len + 2B symbol_count + 9B per entry */
    out_result->estimated_header_bits =
        (4 + 8 + 2 + out_result->unique_symbol_count * 9) * 8;

    out_result->average_code_length = (double)total_bits / (double)input_len;
    out_result->compression_ratio =
        (total_bits > 0) ? ((double)out_result->original_size_bits / (double)total_bits) : 0.0;
    out_result->percentage_saved =
        (out_result->original_size_bits > 0)
            ? (((double)out_result->original_size_bits - (double)total_bits) /
               (double)out_result->original_size_bits) *
                  100.0
            : 0.0;

    out_result->status = HUFF_OK;
    return HUFF_OK;
}

static HuffStatus append_decoded(HuffDecodeResult* res,
                                 size_t* cap,
                                 uint8_t byte_val,
                                 size_t bit_start,
                                 size_t bit_end,
                                 const char* matched_code) {
    if (res->decoded_len + 1 >= *cap) {
        size_t new_cap = (*cap == 0) ? 64 : (*cap * 2);
        if (new_cap < *cap) return HUFF_ERR_OVERFLOW;

        uint8_t* new_bytes = (uint8_t*)realloc(res->decoded_bytes, new_cap + 1);
        if (!new_bytes) return HUFF_ERR_OUT_OF_MEMORY;
        res->decoded_bytes = new_bytes;

        HuffDecodeStep* new_steps =
            (HuffDecodeStep*)realloc(res->decode_steps, new_cap * sizeof(HuffDecodeStep));
        if (!new_steps) return HUFF_ERR_OUT_OF_MEMORY;
        res->decode_steps = new_steps;

        *cap = new_cap;
    }

    res->decoded_bytes[res->decoded_len] = byte_val;
    res->decoded_bytes[res->decoded_len + 1] = '\0';

    HuffDecodeStep* step = &res->decode_steps[res->decode_step_count];
    step->bit_start = bit_start;
    step->bit_end = bit_end;
    step->decoded_byte = byte_val;
    snprintf(step->matched_code, sizeof(step->matched_code), "%s", matched_code);

    res->decoded_len++;
    res->decode_step_count++;
    return HUFF_OK;
}

HuffStatus huff_decode_bitstring(const HuffNode* root,
                                 const char* bitstring,
                                 size_t bit_len,
                                 HuffDecodeResult* out_result) {
    if (!out_result) return HUFF_ERR_NULL_POINTER;
    memset(out_result, 0, sizeof(HuffDecodeResult));

    if (bit_len > 0 && !bitstring) {
        set_error(&out_result->status, out_result->error_message,
                  HUFF_ERR_NULL_POINTER, "bitstring pointer is NULL");
        return out_result->status;
    }

    /* Validate all characters are strictly '0' or '1' */
    for (size_t i = 0; i < bit_len; ++i) {
        if (bitstring[i] != '0' && bitstring[i] != '1') {
            char msg[128];
            snprintf(msg, sizeof(msg), "invalid character '%c' at bit index %zu", bitstring[i], i);
            set_error(&out_result->status, out_result->error_message,
                      HUFF_ERR_INVALID_BITSTREAM, msg);
            return out_result->status;
        }
    }

    if (bit_len == 0) {
        out_result->decoded_bytes = (uint8_t*)calloc(1, 1);
        if (!out_result->decoded_bytes) {
            set_error(&out_result->status, out_result->error_message,
                      HUFF_ERR_OUT_OF_MEMORY, "empty decoded allocation failed");
            return HUFF_ERR_OUT_OF_MEMORY;
        }
        out_result->status = HUFF_OK;
        return HUFF_OK;
    }

    if (!root) {
        set_error(&out_result->status, out_result->error_message,
                  HUFF_ERR_EMPTY_TREE, "cannot decode non-empty bitstream with NULL tree");
        return out_result->status;
    }

    size_t cap = 64;
    out_result->decoded_bytes = (uint8_t*)calloc(cap + 1, 1);
    out_result->decode_steps = (HuffDecodeStep*)calloc(cap, sizeof(HuffDecodeStep));
    if (!out_result->decoded_bytes || !out_result->decode_steps) {
        huff_decode_result_free(out_result);
        set_error(&out_result->status, out_result->error_message,
                  HUFF_ERR_OUT_OF_MEMORY, "decode buffer allocation failed");
        return HUFF_ERR_OUT_OF_MEMORY;
    }

    if (root->is_leaf && !root->left && !root->right) {
        /* Single unique symbol tree: every '0' bit maps to root->symbol */
        for (size_t i = 0; i < bit_len; ++i) {
            if (bitstring[i] != '0') {
                huff_decode_result_free(out_result);
                set_error(&out_result->status, out_result->error_message,
                          HUFF_ERR_INVALID_PATH,
                          "single-symbol tree expects only '0' bits");
                return HUFF_ERR_INVALID_PATH;
            }
            HuffStatus st = append_decoded(out_result, &cap, root->symbol, i, i, "0");
            if (st != HUFF_OK) {
                huff_decode_result_free(out_result);
                set_error(&out_result->status, out_result->error_message, st,
                          "failed while appending decoded byte");
                return st;
            }
        }
        out_result->status = HUFF_OK;
        return HUFF_OK;
    }

    const HuffNode* curr = root;
    size_t code_start = 0;
    char current_code[257];
    size_t code_pos = 0;

    for (size_t i = 0; i < bit_len; ++i) {
        char bit = bitstring[i];
        if (code_pos >= 256) {
            huff_decode_result_free(out_result);
            set_error(&out_result->status, out_result->error_message,
                      HUFF_ERR_INVALID_PATH, "code length exceeded 256 bits");
            return HUFF_ERR_INVALID_PATH;
        }
        current_code[code_pos++] = bit;
        current_code[code_pos] = '\0';

        curr = (bit == '0') ? curr->left : curr->right;
        if (!curr) {
            huff_decode_result_free(out_result);
            set_error(&out_result->status, out_result->error_message,
                      HUFF_ERR_INVALID_PATH, "traversed null child in Huffman tree");
            return HUFF_ERR_INVALID_PATH;
        }

        if (curr->is_leaf) {
            HuffStatus st = append_decoded(out_result, &cap, curr->symbol,
                                           code_start, i, current_code);
            if (st != HUFF_OK) {
                huff_decode_result_free(out_result);
                set_error(&out_result->status, out_result->error_message, st,
                          "failed while appending decoded byte");
                return st;
            }
            curr = root;
            code_start = i + 1;
            code_pos = 0;
        }
    }

    if (curr != root) {
        huff_decode_result_free(out_result);
        set_error(&out_result->status, out_result->error_message,
                  HUFF_ERR_TRUNCATED_CODE,
                  "trailing bits do not reach a leaf node in the Huffman tree");
        return HUFF_ERR_TRUNCATED_CODE;
    }

    out_result->status = HUFF_OK;
    return HUFF_OK;
}

void huff_compression_result_free(HuffCompressionResult* result) {
    if (!result) return;
    huff_free_tree(result->tree_root);
    result->tree_root = NULL;

    free(result->code_table);
    result->code_table = NULL;
    result->code_table_len = 0;

    free(result->node_snapshots);
    result->node_snapshots = NULL;
    result->node_snapshot_count = 0;

    free(result->build_steps);
    result->build_steps = NULL;
    result->build_step_count = 0;

    free(result->bitstring);
    result->bitstring = NULL;
    result->encoded_bit_count = 0;

    free(result->packed_bytes);
    result->packed_bytes = NULL;
    result->packed_byte_count = 0;
}

void huff_decode_result_free(HuffDecodeResult* result) {
    if (!result) return;
    free(result->decoded_bytes);
    result->decoded_bytes = NULL;
    result->decoded_len = 0;

    free(result->decode_steps);
    result->decode_steps = NULL;
    result->decode_step_count = 0;
}
