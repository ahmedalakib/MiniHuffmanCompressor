#include "huffman_internal.h"

#include <stdlib.h>
#include <string.h>

int huff_node_compare(const HuffNode* a, const HuffNode* b) {
    if (a->frequency < b->frequency) return -1;
    if (a->frequency > b->frequency) return 1;
    if (a->order < b->order) return -1;
    if (a->order > b->order) return 1;
    return 0;
}

static void swap_nodes(HuffNode** a, HuffNode** b) {
    HuffNode* tmp = *a;
    *a = *b;
    *b = tmp;
}

static void sift_up(HuffMinHeap* heap, size_t idx) {
    while (idx > 0) {
        size_t parent = (idx - 1) / 2;
        if (huff_node_compare(heap->items[idx], heap->items[parent]) < 0) {
            swap_nodes(&heap->items[idx], &heap->items[parent]);
            idx = parent;
        } else {
            break;
        }
    }
}

static void sift_down(HuffMinHeap* heap, size_t idx) {
    for (;;) {
        size_t smallest = idx;
        size_t left = 2 * idx + 1;
        size_t right = 2 * idx + 2;

        if (left < heap->size && huff_node_compare(heap->items[left], heap->items[smallest]) < 0) {
            smallest = left;
        }
        if (right < heap->size && huff_node_compare(heap->items[right], heap->items[smallest]) < 0) {
            smallest = right;
        }
        if (smallest != idx) {
            swap_nodes(&heap->items[idx], &heap->items[smallest]);
            idx = smallest;
        } else {
            break;
        }
    }
}

HuffStatus huff_heap_init(HuffMinHeap* heap, size_t capacity) {
    if (!heap) return HUFF_ERR_NULL_POINTER;
    heap->items = NULL;
    heap->size = 0;
    heap->capacity = 0;
    if (capacity == 0) return HUFF_OK;

    heap->items = (HuffNode**)calloc(capacity, sizeof(HuffNode*));
    if (!heap->items) {
        return HUFF_ERR_OUT_OF_MEMORY;
    }
    heap->capacity = capacity;
    return HUFF_OK;
}

void huff_heap_destroy(HuffMinHeap* heap) {
    if (!heap) return;
    free(heap->items);
    heap->items = NULL;
    heap->size = 0;
    heap->capacity = 0;
}

HuffStatus huff_heap_push(HuffMinHeap* heap, HuffNode* node) {
    if (!heap || !node) return HUFF_ERR_NULL_POINTER;
    if (heap->size >= heap->capacity) {
        size_t new_cap = heap->capacity == 0 ? 16 : heap->capacity * 2;
        HuffNode** resized = (HuffNode**)realloc(heap->items, new_cap * sizeof(HuffNode*));
        if (!resized) return HUFF_ERR_OUT_OF_MEMORY;
        heap->items = resized;
        heap->capacity = new_cap;
    }
    heap->items[heap->size] = node;
    sift_up(heap, heap->size);
    heap->size++;
    return HUFF_OK;
}

HuffNode* huff_heap_pop(HuffMinHeap* heap) {
    if (!heap || heap->size == 0) return NULL;
    HuffNode* top = heap->items[0];
    heap->size--;
    if (heap->size > 0) {
        heap->items[0] = heap->items[heap->size];
        sift_down(heap, 0);
    }
    return top;
}

static int qsort_cmp_nodes(const void* pa, const void* pb) {
    const HuffNode* a = *(const HuffNode* const*)pa;
    const HuffNode* b = *(const HuffNode* const*)pb;
    return huff_node_compare(a, b);
}

void huff_heap_snapshot_ids(const HuffMinHeap* heap, int out_ids[256], size_t* out_len) {
    if (!heap || !out_len) return;
    size_t n = heap->size;
    if (n > 256) n = 256;
    *out_len = n;
    if (n == 0) return;

    HuffNode* tmp[256];
    for (size_t i = 0; i < n; ++i) {
        tmp[i] = heap->items[i];
    }
    qsort(tmp, n, sizeof(HuffNode*), qsort_cmp_nodes);
    for (size_t i = 0; i < n; ++i) {
        out_ids[i] = tmp[i]->id;
    }
}
