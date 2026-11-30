#include "../src/engine/huffman.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void assert_round_trip(const char* label, const uint8_t* data, size_t len) {
    HuffCompressionResult comp;
    HuffStatus cst = huff_compress_buffer(data, len, &comp);
    assert(cst == HUFF_OK);
    assert(comp.status == HUFF_OK);
    assert(comp.input_byte_count == len);
    assert(comp.original_size_bits == len * 8);
    assert(comp.bitstring != NULL);
    assert(strlen(comp.bitstring) == comp.encoded_bit_count);

    /* Verify prefix-free property across all codes */
    for (size_t i = 0; i < comp.code_table_len; ++i) {
        assert(comp.code_table[i].code_length > 0);
        for (size_t j = 0; j < comp.code_table_len; ++j) {
            if (i != j) {
                size_t l1 = comp.code_table[i].code_length;
                size_t l2 = comp.code_table[j].code_length;
                if (l1 <= l2) {
                    assert(strncmp(comp.code_table[i].code, comp.code_table[j].code, l1) != 0);
                }
            }
        }
    }

    HuffDecodeResult dec;
    HuffStatus dst = huff_decode_bitstring(comp.tree_root,
                                           comp.bitstring,
                                           comp.encoded_bit_count,
                                           &dec);
    assert(dst == HUFF_OK);
    assert(dec.status == HUFF_OK);
    assert(dec.decoded_len == len);
    if (len > 0) {
        assert(memcmp(dec.decoded_bytes, data, len) == 0);
    }

    printf("[PASS] %-24s | orig=%zu bits, encoded=%zu bits, ratio=%.2f:1, saved=%.2f%%\n",
           label,
           comp.original_size_bits,
           comp.encoded_payload_bits,
           comp.compression_ratio,
           comp.percentage_saved);

    huff_decode_result_free(&dec);
    huff_compression_result_free(&comp);
}

static void test_empty_input(void) {
    assert_round_trip("empty_input", (const uint8_t*)"", 0);
}

static void test_single_character(void) {
    const uint8_t ch = 'X';
    assert_round_trip("single_character", &ch, 1);
}

static void test_repeated_characters(void) {
    uint8_t buf[256];
    memset(buf, 'A', sizeof(buf));
    assert_round_trip("repeated_characters", buf, sizeof(buf));
}

static void test_normal_sentence(void) {
    const char* s = "Huffman coding assigns shorter codes to frequent characters.";
    assert_round_trip("normal_sentence", (const uint8_t*)s, strlen(s));
}

static void test_spaces_and_punctuation(void) {
    const char* s = "  Hello, World! \t\n 123... ??? --- (a+b)*[c/d] = {ok};  ";
    assert_round_trip("spaces_punctuation", (const uint8_t*)s, strlen(s));
}

static void test_long_text(void) {
    const char* chunk = "Mini Huffman Compressor demonstrates greedy prefix coding in pure C11.\n";
    size_t clen = strlen(chunk);
    size_t reps = 200;
    uint8_t* big = (uint8_t*)malloc(clen * reps);
    assert(big != NULL);
    for (size_t i = 0; i < reps; ++i) {
        memcpy(big + i * clen, chunk, clen);
    }
    assert_round_trip("long_text", big, clen * reps);
    free(big);
}

static void test_all_256_bytes_and_utf8(void) {
    uint8_t all[256];
    for (int i = 0; i < 256; ++i) {
        all[i] = (uint8_t)i;
    }
    assert_round_trip("all_256_bytes", all, 256);

    const char* utf8 = "Huffman UTF-8: \xC3\xA9\xC3\xB1\xE2\x9C\x93";
    assert_round_trip("utf8_bytes", (const uint8_t*)utf8, strlen(utf8));
}

static void test_invalid_encoded_data(void) {
    const char* sample = "ABRACADABRA";
    HuffCompressionResult comp;
    assert(huff_compress_buffer((const uint8_t*)sample, strlen(sample), &comp) == HUFF_OK);

    HuffDecodeResult dec;

    /* 1. Invalid characters in bitstring */
    assert(huff_decode_bitstring(comp.tree_root, "01021", 5, &dec) == HUFF_ERR_INVALID_BITSTREAM);
    assert(dec.decoded_bytes == NULL);
    huff_decode_result_free(&dec);

    /* 2. Truncated bitstring (incomplete Huffman code) */
    if (comp.encoded_bit_count > 1) {
        /* Append a single leaf-prefix bit that cannot terminate if tree has depth >= 2,
           or specifically pick a non-leaf prefix from code_table */
        const char* longest = "";
        size_t max_len = 0;
        for (size_t i = 0; i < comp.code_table_len; ++i) {
            if (comp.code_table[i].code_length > max_len) {
                max_len = comp.code_table[i].code_length;
                longest = comp.code_table[i].code;
            }
        }
        assert(max_len >= 2);
        assert(huff_decode_bitstring(comp.tree_root, longest, max_len - 1, &dec) ==
               HUFF_ERR_TRUNCATED_CODE);
        huff_decode_result_free(&dec);
    }

    /* 3. Empty tree with non-empty bitstream */
    assert(huff_decode_bitstring(NULL, "0101", 4, &dec) == HUFF_ERR_EMPTY_TREE);
    huff_decode_result_free(&dec);

    /* 4. Null pointer guards */
    assert(huff_compress_buffer((const uint8_t*)sample, strlen(sample), NULL) ==
           HUFF_ERR_NULL_POINTER);
    assert(huff_decode_bitstring(comp.tree_root, "01", 2, NULL) == HUFF_ERR_NULL_POINTER);

    huff_compression_result_free(&comp);

    /* 5. Single-symbol tree rejects '1' bit */
    const uint8_t one = 'Z';
    assert(huff_compress_buffer(&one, 1, &comp) == HUFF_OK);
    assert(huff_decode_bitstring(comp.tree_root, "1", 1, &dec) == HUFF_ERR_INVALID_PATH);
    huff_decode_result_free(&dec);
    huff_compression_result_free(&comp);

    printf("[PASS] invalid_encoded_data     | rejected bad bits, truncated code, NULL tree, invalid single-symbol path\n");
}

int main(void) {
    test_empty_input();
    test_single_character();
    test_repeated_characters();
    test_normal_sentence();
    test_spaces_and_punctuation();
    test_long_text();
    test_all_256_bytes_and_utf8();
    test_invalid_encoded_data();
    printf("\nAll pure C11 Huffman engine tests passed!\n");
    return 0;
}
