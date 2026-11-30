cmake_minimum_required(VERSION 3.20)
project(MiniHuffmanCompressor VERSION 1.0.0 LANGUAGES C CXX)

# Pure C11 Engine Standard
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# C++17 for Qt 6 GUI layer only
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 1. Pure C11 Huffman Engine Library (zero Qt/C++ dependencies)
add_library(huffman_c_engine STATIC
    src/engine/huffman.h
    src/engine/huffman_internal.h
    src/engine/huffman_heap.c
    src/engine/huffman_tree.c
    src/engine/huffman_codec.c
)

target_include_directories(huffman_c_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(huffman_c_engine PRIVATE -Wall -Wextra -Wpedantic)
endif()

# 2. Pure C Unit Tests
enable_testing()

add_executable(c_engine_tests tests/c_engine_tests.c)
target_link_libraries(c_engine_tests PRIVATE huffman_c_engine)
set_target_properties(c_engine_tests PROPERTIES LINKER_LANGUAGE C)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(c_engine_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME CEngineTests COMMAND c_engine_tests)

# 3. Qt 6 Widgets UI Library
find_package(Qt6 COMPONENTS Core Gui Widgets Test REQUIRED)

add_library(huffman_qt_ui STATIC
    src/ui/HuffmanSession.h
    src/ui/DashboardPage.h
    src/ui/TextInputPage.h
    src/ui/FrequencyPage.h
    src/ui/HuffmanTreeView.h
    src/ui/TreeVisualizerPage.h
    src/ui/CodeTablePage.h
    src/ui/EncodingPage.h
    src/ui/DecodingPage.h
    src/ui/ComparisonPage.h
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
)
set_target_properties(huffman_qt_ui PROPERTIES AUTOMOC ON)
target_link_libraries(huffman_qt_ui PUBLIC
    huffman_c_engine
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

# 4. Desktop Application Executable
qt_add_executable(MiniHuffmanCompressor
    WIN32
    src/main.cpp
    resources/resources.qrc
    resources/app_icon.rc
)
set_target_properties(MiniHuffmanCompressor PROPERTIES AUTORCC ON)
target_link_libraries(MiniHuffmanCompressor PRIVATE huffman_qt_ui)

# 5. Qt 6 UI Integration Smoke Tests
add_executable(ui_smoke_tests tests/ui_smoke_tests.cpp resources/resources.qrc)
set_target_properties(ui_smoke_tests PROPERTIES AUTOMOC ON AUTORCC ON)
target_link_libraries(ui_smoke_tests PRIVATE
    huffman_qt_ui
    Qt6::Test
)
add_test(NAME UiSmokeTests COMMAND ui_smoke_tests)
set_tests_properties(UiSmokeTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
