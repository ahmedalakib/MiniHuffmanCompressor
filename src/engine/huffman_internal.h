#ifndef MINI_HUFFMAN_INTERNAL_H
#define MINI_HUFFMAN_INTERNAL_H

#include "huffman.h"

typedef struct HuffMinHeap {
    HuffNode** items;
    size_t size;
    size_t capacity;
} HuffMinHeap;

HuffStatus huff_heap_init(HuffMinHeap* heap, size_t capacity);
void huff_heap_destroy(HuffMinHeap* heap);
HuffStatus huff_heap_push(HuffMinHeap* heap, HuffNode* node);
HuffNode* huff_heap_pop(HuffMinHeap* heap);
void huff_heap_snapshot_ids(const HuffMinHeap* heap, int out_ids[256], size_t* out_len);
int huff_node_compare(const HuffNode* a, const HuffNode* b);

HuffStatus huff_build_tree_and_codes(HuffCompressionResult* res);

#endif /* MINI_HUFFMAN_INTERNAL_H */
