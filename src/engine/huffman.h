#ifndef MINI_HUFFMAN_ENGINE_H
#define MINI_HUFFMAN_ENGINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Explicit error/status codes for the pure C11 Huffman engine.
 */
typedef enum HuffStatus {
    HUFF_OK = 0,
    HUFF_ERR_NULL_POINTER = 1,
    HUFF_ERR_OUT_OF_MEMORY = 2,
    HUFF_ERR_EMPTY_TREE = 3,
    HUFF_ERR_INVALID_BITSTREAM = 4,
    HUFF_ERR_TRUNCATED_CODE = 5,
    HUFF_ERR_INVALID_PATH = 6,
    HUFF_ERR_SIZE_MISMATCH = 7,
    HUFF_ERR_OVERFLOW = 8
} HuffStatus;

/**
 * @brief Return a human-readable string describing a HuffStatus code.
 */
const char* huff_status_string(HuffStatus status);

/**
 * @brief Node in the Huffman binary tree.
 */
typedef struct HuffNode {
    uint8_t symbol;
    uint64_t frequency;
    uint64_t order;
    int id;
    bool is_leaf;
    struct HuffNode* left;
    struct HuffNode* right;
} HuffNode;

/**
 * @brief Codebook entry for a unique byte symbol.
 */
typedef struct HuffCodeEntry {
    uint8_t symbol;
    uint64_t frequency;
    char code[257];
    size_t code_length;
} HuffCodeEntry;

/**
 * @brief Flat snapshot of a tree node used for step-by-step visualization.
 */
typedef struct HuffNodeSnapshot {
    int id;
    uint8_t symbol;
    uint64_t frequency;
    bool is_leaf;
    int left_id;
    int right_id;
    char code[257];
} HuffNodeSnapshot;

typedef enum HuffStepType {
    HUFF_STEP_INIT = 0,
    HUFF_STEP_SELECT = 1,
    HUFF_STEP_MERGE = 2,
    HUFF_STEP_COMPLETE = 3
} HuffStepType;

/**
 * @brief Snapshot of one greedy step during Huffman tree construction.
 */
typedef struct HuffBuildStep {
    HuffStepType type;
    int queue_ids[256];
    size_t queue_len;
    int first_selected_id;
    int second_selected_id;
    int merged_id;
    char explanation[256];
} HuffBuildStep;

/**
 * @brief Trace entry produced during step-by-step decoding.
 */
typedef struct HuffDecodeStep {
    size_t bit_start;
    size_t bit_end;
    uint8_t decoded_byte;
    char matched_code[257];
} HuffDecodeStep;

/**
 * @brief Complete compression result produced by the pure C11 engine.
 *
 * Text interface convention:
 *   The engine processes raw UTF-8/ASCII bytes (0..255). Callers presenting
 *   individual byte entries in a UI must treat bytes >= 0x80 as raw UTF-8
 *   octets rather than standalone Unicode characters.
 */
typedef struct HuffCompressionResult {
    HuffStatus status;
    char error_message[256];

    size_t input_byte_count;
    size_t unique_symbol_count;
    uint64_t frequencies[256];

    HuffNode* tree_root;
    HuffCodeEntry* code_table;
    size_t code_table_len;

    /* Visualization snapshots from the actual C tree build */
    HuffNodeSnapshot* node_snapshots;
    size_t node_snapshot_count;
    HuffBuildStep* build_steps;
    size_t build_step_count;

    /* Bitstring representation ('0'/'1' characters) for inspection/decoding */
    char* bitstring;
    size_t encoded_bit_count;

    /* Packed binary bitstream payload */
    uint8_t* packed_bytes;
    size_t packed_byte_count;
    uint8_t valid_bits_last_byte;

    /* Compression metrics */
    size_t original_size_bits;
    size_t encoded_payload_bits;
    size_t estimated_header_bits; /* Simulated container metadata overhead for file comparison */
    double average_code_length;
    double compression_ratio;
    double percentage_saved;
} HuffCompressionResult;

/**
 * @brief Result returned by the C11 Huffman decoder.
 */
typedef struct HuffDecodeResult {
    HuffStatus status;
    char error_message[256];

    uint8_t* decoded_bytes;
    size_t decoded_len;

    HuffDecodeStep* decode_steps;
    size_t decode_step_count;
} HuffDecodeResult;

/**
 * @brief Count byte frequencies (0..255) over `input_len` bytes.
 */
HuffStatus huff_count_frequencies(const uint8_t* input,
                                  size_t input_len,
                                  uint64_t frequencies[256]);

/**
 * @brief Build a Huffman binary tree using a manual min-priority queue,
 *        generate prefix-free codes recursively, and encode `input`.
 *
 * Caller must release the returned result via `huff_compression_result_free`.
 */
HuffStatus huff_compress_buffer(const uint8_t* input,
                                size_t input_len,
                                HuffCompressionResult* out_result);

/**
 * @brief Decode a '0'/'1' bitstring using the given Huffman tree.
 *
 * Validates all characters in `bitstring`, checks for truncated codes and
 * invalid traversal paths, and produces a step-by-step decoding trace.
 * If `expected_symbol_count > 0` (optional when known, or pass 0 if unknown),
 * validates exact decoded byte count.
 *
 * Caller must release `out_result` via `huff_decode_result_free`.
 */
HuffStatus huff_decode_bitstring(const HuffNode* root,
                                 const char* bitstring,
                                 size_t bit_len,
                                 HuffDecodeResult* out_result);

/**
 * @brief Free a Huffman binary tree recursively.
 */
void huff_free_tree(HuffNode* root);

/**
 * @brief Free all memory owned by a HuffCompressionResult.
 */
void huff_compression_result_free(HuffCompressionResult* result);

/**
 * @brief Free all memory owned by a HuffDecodeResult.
 */
void huff_decode_result_free(HuffDecodeResult* result);

/**
 * @brief Format a byte value into a safe display label (distinguishing ASCII vs UTF-8 raw byte).
 */
void huff_format_byte_label(uint8_t byte_val, char* out_buf, size_t buf_size);

#ifdef __cplusplus
}
#endif

#endif /* MINI_HUFFMAN_ENGINE_H */
