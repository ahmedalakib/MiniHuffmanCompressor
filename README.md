# Mini Huffman Compressor

**Mini Huffman Compressor** is an educational desktop text-compression application combining a **pure C (C11)** Huffman Coding engine with a modern dark-themed **Qt 6 Widgets** graphical interface.

---

## Architecture

- **Pure C11 Engine (`src/engine/`)**:
  - `huffman.h`: Clean C-compatible API (`extern "C"`), status codes (`HuffStatus`), and result structures.
  - `huffman_heap.c`: Manually implemented binary min-priority queue (`HuffMinHeap`) with deterministic tie-breaking.
  - `huffman_tree.c`: Byte frequency counter (`0..255`), greedy Huffman binary tree builder with step-by-step construction snapshots, recursive code generator, and tree memory deallocation.
  - `huffman_codec.c`: Text/byte encoder (producing both human-readable `'0'/'1'` bitstrings and packed bytes), validated bitstream decoder with step-by-step traversal trace, compression statistics, and full resource cleanup.
- **Qt 6 Widgets GUI (`src/ui/`)**:
  - Dark navy (`#0B0F19`), panel (`#151C2C`), purple (`#8B5CF6`), and teal (`#14B8A6`) design.
  - Consumes only the C API from `huffman.h`.
- **C Unit Tests (`tests/c_engine_tests.c`)**:
  - Covers empty input, single unique character, repeated characters, normal sentences, spaces & punctuation, long text, all 256 byte values / UTF-8 octets, and invalid bitstream / truncated code / NULL-pointer error paths.

---

## Text Interface Semantics (ASCII & UTF-8)

The C11 engine processes **UTF-8 / ASCII byte sequences (`0..255`)**:
- Bytes `0x00..0x7F` represent standard 7-bit ASCII characters (`'A'`, `SPACE`, `\n`, `\t`, etc.).
- Bytes `0x80..0xFF` are explicitly labeled as **`UTF-8 byte 0xXX`** in both `huff_format_byte_label()` and the GUI tables—individual UTF-8 continuation or lead bytes are never misrepresented as standalone Unicode characters.

---

## How the Huffman Algorithm Works

1. **Frequency Counting (`O(n)`)**: Count occurrences of each byte value `0..255` across `n` input bytes.
2. **Min-Priority Queue (`O(k log k)`)**: Insert each unique byte (`k <= 256`) as a leaf node into a manual binary min-heap ordered by `(frequency, creation_order)`.
3. **Greedy Tree Construction (`O(k log k)`)**: Repeatedly pop the two minimum-frequency nodes, merge them into a new internal node with `frequency = left->frequency + right->frequency`, and push the parent back into the heap. (For `k == 1`, a single-symbol tree assigns code `"0"` directly.)
4. **Recursive Code Generation (`O(k)`)**: Traverse left edges as `'0'` and right edges as `'1'` to assign prefix-free binary codes to every leaf.
5. **Encoding & Decoding (`O(n)`)**: Replace each input byte with its variable-length code, and decode bit-by-bit by walking from the root to a leaf while rejecting invalid characters (`'0'`/`'1'` only) and truncated trailing codes.

---

## Compression Metrics & Overhead Distinction

- **Original Size (bits)**: `input_byte_count * 8`
- **Encoded Payload Size (bits)**: Exact sum of `frequency * code_length` across all input bytes
- **Estimated Header Metadata (bits)**: `(4B magic + 8B original_len + 2B symbol_count + 9B * unique_symbols) * 8` — clearly displayed separately so users see why small inputs can exceed the original size once file container metadata is included.
- **Average Code Length**: `encoded_payload_bits / input_byte_count`
- **Compression Ratio**: `original_size_bits / encoded_payload_bits`
- **Percentage Saved**: `((original_size_bits - encoded_payload_bits) / original_size_bits) * 100`

---

## Application Pages

1. **Dashboard**: Application overview, total compression operations, cumulative input bytes & encoded bits, and recent activity table.
2. **Text Input**: Multiline UTF-8/ASCII editor, live character/byte/bit counter, sample loader, clear button, input validation, and compression trigger.
3. **Frequency Analysis**: Unique symbol count, total byte count, sortable frequency & probability table, and custom gradient frequency bar chart.
4. **Huffman Tree Visualization**: Interactive `QGraphicsView` tree built from the C engine's actual `HuffNodeSnapshot` and `HuffBuildStep` records, with `0`/`1` edge labels, step-by-step controls (`Start`, `Previous`, `Next`, `Play`, `Pause`, `Final Tree`, `Fit View`), and teal root-to-leaf path highlighting.
5. **Huffman Code Table**: Lists symbol, frequency, binary code, code length, and total bit contribution; selecting a row highlights its path in the Huffman Tree Visualization.
6. **Encoding**: Displays original text, generated binary sequence, encoded bit count, container header overhead, and a per-byte mapping table showing how 8-bit bytes become variable-length codes.
7. **Decoding**: Editable bitstream tester, `Decode Bitstream` and `Test Invalid Bitstream` actions, step-by-step root-to-leaf decoding trace, and explicit `HuffStatus` error reporting.
8. **Results Comparison**: Side-by-side original vs. decoded text, bit-level metrics, header overhead summary, and exact byte-for-byte verification status.

Screenshots of all eight application pages are saved in `docs/screenshots/`:
- `docs/screenshots/1_dashboard.png`
- `docs/screenshots/2_text_input.png`
- `docs/screenshots/3_frequency_analysis.png`
- `docs/screenshots/4_huffman_tree.png`
- `docs/screenshots/5_code_table.png`
- `docs/screenshots/6_encoding.png`
- `docs/screenshots/7_decoding.png`
- `docs/screenshots/8_results_comparison.png`

---

## Building & Running

### Prerequisites
- C11 compiler (`gcc`, `clang`, or `MSVC`)
- C++17 compiler (for Qt 6 Widgets layer)
- CMake 3.20+ and Ninja (or Make / MSBuild)
- Qt 6 (`Core`, `Gui`, `Widgets`)

### Build & Test (Windows MinGW + Ninja)
```powershell
$env:PATH = "C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.8.3\mingw_64\bin;$env:PATH"
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/mingw_64"
cmake --build build
ctest --test-dir build --output-on-failure
```

### Deploy Qt DLLs & Run (Windows)
```powershell
windeployqt build\MiniHuffmanCompressor.exe
.\build\MiniHuffmanCompressor.exe
```

### Build & Test (Linux)
```bash
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
./build/MiniHuffmanCompressor
```
"# MiniHuffmanCompressor" 
