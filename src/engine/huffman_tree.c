#include "huffman_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char* huff_status_string(HuffStatus status) {
    switch (status) {
        case HUFF_OK: return "Success";
        case HUFF_ERR_NULL_POINTER: return "Null pointer passed to Huffman engine";
        case HUFF_ERR_OUT_OF_MEMORY: return "Memory allocation failed";
        case HUFF_ERR_EMPTY_TREE: return "Cannot decode with an empty Huffman tree";
        case HUFF_ERR_INVALID_BITSTREAM: return "Bitstream contains characters other than '0' and '1'";
        case HUFF_ERR_TRUNCATED_CODE: return "Encoded bitstream ends mid-code (truncated Huffman code)";
        case HUFF_ERR_INVALID_PATH: return "Invalid traversal path in Huffman tree";
        case HUFF_ERR_SIZE_MISMATCH: return "Decoded byte count mismatch";
        case HUFF_ERR_OVERFLOW: return "Integer or buffer size overflow detected";
        default: return "Unknown Huffman engine error";
    }
}

void huff_format_byte_label(uint8_t byte_val, char* out_buf, size_t buf_size) {
    if (!out_buf || buf_size == 0) return;

    if (byte_val == '\n') {
        snprintf(out_buf, buf_size, "\\n (LF)");
    } else if (byte_val == '\r') {
        snprintf(out_buf, buf_size, "\\r (CR)");
    } else if (byte_val == '\t') {
        snprintf(out_buf, buf_size, "\\t (TAB)");
    } else if (byte_val == ' ') {
        snprintf(out_buf, buf_size, "SPACE");
    } else if (byte_val >= 33 && byte_val <= 126) {
        snprintf(out_buf, buf_size, "'%c'", (char)byte_val);
    } else if (byte_val < 0x80) {
        snprintf(out_buf, buf_size, "ASCII 0x%02X", (unsigned int)byte_val);
    } else {
        /* Explicit distinction: never misrepresent a single UTF-8 octet as a Unicode character */
        snprintf(out_buf, buf_size, "UTF-8 byte 0x%02X", (unsigned int)byte_val);
    }
}

HuffStatus huff_count_frequencies(const uint8_t* input,
                                  size_t input_len,
                                  uint64_t frequencies[256]) {
    if (!frequencies) return HUFF_ERR_NULL_POINTER;
    memset(frequencies, 0, sizeof(uint64_t) * 256);
    if (input_len == 0) return HUFF_OK;
    if (!input) return HUFF_ERR_NULL_POINTER;

    for (size_t i = 0; i < input_len; ++i) {
        frequencies[input[i]]++;
    }
    return HUFF_OK;
}

void huff_free_tree(HuffNode* root) {
    if (!root) return;
    huff_free_tree(root->left);
    huff_free_tree(root->right);
    free(root);
}

static HuffNode* alloc_node(uint8_t symbol,
                            uint64_t frequency,
                            uint64_t order,
                            int id,
                            bool is_leaf,
                            HuffNode* left,
                            HuffNode* right) {
    HuffNode* node = (HuffNode*)calloc(1, sizeof(HuffNode));
    if (!node) return NULL;
    node->symbol = symbol;
    node->frequency = frequency;
    node->order = order;
    node->id = id;
    node->is_leaf = is_leaf;
    node->left = left;
    node->right = right;
    return node;
}

static void record_snapshot(HuffCompressionResult* res, const HuffNode* node) {
    HuffNodeSnapshot* snap = &res->node_snapshots[node->id];
    snap->id = node->id;
    snap->symbol = node->symbol;
    snap->frequency = node->frequency;
    snap->is_leaf = node->is_leaf;
    snap->left_id = node->left ? node->left->id : -1;
    snap->right_id = node->right ? node->right->id : -1;
    snap->code[0] = '\0';
}

static void describe_node(const HuffNode* node, char* buf, size_t buf_size) {
    if (!node) {
        snprintf(buf, buf_size, "null");
        return;
    }
    if (node->is_leaf) {
        char lbl[32];
        huff_format_byte_label(node->symbol, lbl, sizeof(lbl));
        snprintf(buf, buf_size, "%s (%llu)", lbl, (unsigned long long)node->frequency);
    } else {
        snprintf(buf, buf_size, "Internal#%d (%llu)", node->id, (unsigned long long)node->frequency);
    }
}

static void generate_codes_recursive(const HuffNode* node,
                                     char* path_buf,
                                     size_t depth,
                                     char codes_by_byte[256][257],
                                     HuffCompressionResult* res) {
    if (!node) return;
    if (node->is_leaf) {
        if (depth == 0) {
            /* Single unique symbol edge case: assign "0" */
            path_buf[0] = '0';
            path_buf[1] = '\0';
        } else {
            path_buf[depth] = '\0';
        }
        memcpy(codes_by_byte[node->symbol], path_buf, strlen(path_buf) + 1);
        if (res->node_snapshots && node->id >= 0 && (size_t)node->id < res->node_snapshot_count) {
            memcpy(res->node_snapshots[node->id].code, path_buf, strlen(path_buf) + 1);
        }
        return;
    }

    if (depth < 256) {
        path_buf[depth] = '0';
        generate_codes_recursive(node->left, path_buf, depth + 1, codes_by_byte, res);

        path_buf[depth] = '1';
        generate_codes_recursive(node->right, path_buf, depth + 1, codes_by_byte, res);
    }
}

HuffStatus huff_build_tree_and_codes(HuffCompressionResult* res) {
    if (!res) return HUFF_ERR_NULL_POINTER;

    size_t k = 0;
    for (int i = 0; i < 256; ++i) {
        if (res->frequencies[i] > 0) k++;
    }
    res->unique_symbol_count = k;

    if (k == 0) {
        /* Empty input: allocate 1 summary step for the visualizer */
        res->build_steps = (HuffBuildStep*)calloc(1, sizeof(HuffBuildStep));
        if (!res->build_steps) return HUFF_ERR_OUT_OF_MEMORY;
        res->build_step_count = 1;
        res->build_steps[0].type = HUFF_STEP_COMPLETE;
        res->build_steps[0].first_selected_id = -1;
        res->build_steps[0].second_selected_id = -1;
        res->build_steps[0].merged_id = -1;
        snprintf(res->build_steps[0].explanation, sizeof(res->build_steps[0].explanation),
                 "Input is empty. No Huffman tree or codes generated.");
        return HUFF_OK;
    }

    /* Total nodes in a full binary tree with k leaves is 2*k - 1 (at most 511) */
    const size_t max_nodes = (2 * k) - 1;
    const size_t max_steps = (k == 1) ? 2 : (2 * (k - 1) + 2);

    res->node_snapshots = (HuffNodeSnapshot*)calloc(max_nodes, sizeof(HuffNodeSnapshot));
    res->build_steps = (HuffBuildStep*)calloc(max_steps, sizeof(HuffBuildStep));
    res->code_table = (HuffCodeEntry*)calloc(k, sizeof(HuffCodeEntry));
    if (!res->node_snapshots || !res->build_steps || !res->code_table) {
        return HUFF_ERR_OUT_OF_MEMORY;
    }
    res->node_snapshot_count = max_nodes;

    HuffMinHeap heap;
    HuffStatus st = huff_heap_init(&heap, k);
    if (st != HUFF_OK) return st;

    int next_id = 0;
    uint64_t next_order = 0;

    for (int i = 0; i < 256; ++i) {
        if (res->frequencies[i] > 0) {
            HuffNode* leaf = alloc_node((uint8_t)i, res->frequencies[i], next_order++,
                                        next_id++, true, NULL, NULL);
            if (!leaf) {
                while (heap.size > 0) huff_free_tree(huff_heap_pop(&heap));
                huff_heap_destroy(&heap);
                return HUFF_ERR_OUT_OF_MEMORY;
            }
            record_snapshot(res, leaf);
            st = huff_heap_push(&heap, leaf);
            if (st != HUFF_OK) {
                huff_free_tree(leaf);
                while (heap.size > 0) huff_free_tree(huff_heap_pop(&heap));
                huff_heap_destroy(&heap);
                return st;
            }
        }
    }

    size_t step_idx = 0;

    /* Initial queue step */
    {
        HuffBuildStep* s = &res->build_steps[step_idx++];
        s->type = HUFF_STEP_INIT;
        huff_heap_snapshot_ids(&heap, s->queue_ids, &s->queue_len);
        s->first_selected_id = -1;
        s->second_selected_id = -1;
        s->merged_id = -1;
        snprintf(s->explanation, sizeof(s->explanation),
                 "Initialized min-priority queue with %zu unique byte symbol(s) sorted by frequency.",
                 k);
    }

    if (k == 1) {
        res->tree_root = huff_heap_pop(&heap);
        HuffBuildStep* s = &res->build_steps[step_idx++];
        s->type = HUFF_STEP_COMPLETE;
        s->queue_ids[0] = res->tree_root->id;
        s->queue_len = 1;
        s->first_selected_id = -1;
        s->second_selected_id = -1;
        s->merged_id = res->tree_root->id;
        snprintf(s->explanation, sizeof(s->explanation),
                 "Single unique symbol detected: assigned 1-bit prefix code '0'.");
    } else {
        while (heap.size > 1) {
            HuffNode* first = huff_heap_pop(&heap);
            HuffNode* second = huff_heap_pop(&heap);

            /* Record Select Step */
            {
                HuffBuildStep* s = &res->build_steps[step_idx++];
                s->type = HUFF_STEP_SELECT;
                size_t rem_len = 0;
                int rem_ids[256];
                huff_heap_snapshot_ids(&heap, rem_ids, &rem_len);
                s->queue_ids[0] = first->id;
                s->queue_ids[1] = second->id;
                for (size_t j = 0; j < rem_len && (j + 2) < 256; ++j) {
                    s->queue_ids[j + 2] = rem_ids[j];
                }
                s->queue_len = (rem_len + 2 <= 256) ? (rem_len + 2) : 256;
                s->first_selected_id = first->id;
                s->second_selected_id = second->id;
                s->merged_id = -1;

                char d1[64], d2[64];
                describe_node(first, d1, sizeof(d1));
                describe_node(second, d2, sizeof(d2));
                snprintf(s->explanation, sizeof(s->explanation),
                         "Selected two lowest-frequency nodes: %s and %s.", d1, d2);
            }

            HuffNode* merged = alloc_node(0, first->frequency + second->frequency,
                                          next_order++, next_id++, false, first, second);
            if (!merged) {
                huff_free_tree(first);
                huff_free_tree(second);
                while (heap.size > 0) huff_free_tree(huff_heap_pop(&heap));
                huff_heap_destroy(&heap);
                return HUFF_ERR_OUT_OF_MEMORY;
            }
            record_snapshot(res, merged);

            st = huff_heap_push(&heap, merged);
            if (st != HUFF_OK) {
                huff_free_tree(merged);
                while (heap.size > 0) huff_free_tree(huff_heap_pop(&heap));
                huff_heap_destroy(&heap);
                return st;
            }

            /* Record Merge Step */
            {
                HuffBuildStep* s = &res->build_steps[step_idx++];
                s->type = HUFF_STEP_MERGE;
                huff_heap_snapshot_ids(&heap, s->queue_ids, &s->queue_len);
                s->first_selected_id = first->id;
                s->second_selected_id = second->id;
                s->merged_id = merged->id;

                char d1[64], d2[64];
                describe_node(first, d1, sizeof(d1));
                describe_node(second, d2, sizeof(d2));
                snprintf(s->explanation, sizeof(s->explanation),
                         "Merged %s (edge 0) + %s (edge 1) -> Internal#%d (%llu).",
                         d1, d2, merged->id, (unsigned long long)merged->frequency);
            }
        }

        res->tree_root = huff_heap_pop(&heap);

        HuffBuildStep* s = &res->build_steps[step_idx++];
        s->type = HUFF_STEP_COMPLETE;
        s->queue_ids[0] = res->tree_root->id;
        s->queue_len = 1;
        s->first_selected_id = -1;
        s->second_selected_id = -1;
        s->merged_id = res->tree_root->id;
        snprintf(s->explanation, sizeof(s->explanation),
                 "Huffman tree construction complete (%zu unique symbols, total weight %llu).",
                 k, (unsigned long long)res->tree_root->frequency);
    }

    res->build_step_count = step_idx;
    huff_heap_destroy(&heap);

    /* Recursively generate prefix-free codes */
    char codes_by_byte[256][257];
    memset(codes_by_byte, 0, sizeof(codes_by_byte));
    char path_buf[257];
    memset(path_buf, 0, sizeof(path_buf));

    generate_codes_recursive(res->tree_root, path_buf, 0, codes_by_byte, res);

    size_t tbl_idx = 0;
    for (int i = 0; i < 256; ++i) {
        if (res->frequencies[i] > 0) {
            HuffCodeEntry* entry = &res->code_table[tbl_idx++];
            entry->symbol = (uint8_t)i;
            entry->frequency = res->frequencies[i];
            memcpy(entry->code, codes_by_byte[i], strlen(codes_by_byte[i]) + 1);
            entry->code_length = strlen(entry->code);
        }
    }
    res->code_table_len = tbl_idx;

    return HUFF_OK;
}
