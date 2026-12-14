add_executable(huf_algorithm_tests tests/algorithms.c)
target_include_directories(huf_algorithm_tests PRIVATE include src/core)
target_link_libraries(huf_algorithm_tests PRIVATE huf_service huf_core)
target_compile_options(huf_algorithm_tests PRIVATE -Wall -Wextra -Wpedantic)
if(COMMAND huf_static_mingw_runtime)
    huf_static_mingw_runtime(huf_algorithm_tests)
endif()
add_library(huf_header_c89 OBJECT tests/header_c89.c)
target_include_directories(huf_header_c89 PRIVATE include)
set_target_properties(huf_header_c89 PROPERTIES C_STANDARD 90 C_EXTENSIONS OFF)
target_compile_options(huf_header_c89 PRIVATE -pedantic-errors -Wall -Wextra)
foreach(case queues matrix analysis bench)
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/tests-work/${case}")
    add_test(NAME algorithms_${case} COMMAND huf_algorithm_tests ${case})
    set_tests_properties(algorithms_${case} PROPERTIES
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/tests-work/${case}" TIMEOUT 60)
endforeach()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
foreach(case empty single two all256 utf8 large unicode_paths output_conflict invalid_options
        bad_magic bad_version bad_crc reserved symbol_count duplicate zero_frequency
        frequency_mismatch frequency_content padding_bits padding_range single_bits
        truncated extra_payload empty_metadata)
    add_test(NAME cli_${case} COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_SOURCE_DIR}/tests/cli_cases.py" --cli "$<TARGET_FILE:huf_cli>" --case ${case})
    set_tests_properties(cli_${case} PROPERTIES TIMEOUT 90)
endforeach()
add_test(NAME layer_boundaries COMMAND "${Python3_EXECUTABLE}" -B
    "${CMAKE_SOURCE_DIR}/tests/layers.py" "${CMAKE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}")
set(HUF_PYTHON_REFERENCE "F:/dsj-huffman" CACHE PATH "Read-only Python reference project")
if(EXISTS "${HUF_PYTHON_REFERENCE}/codfile.py")
    add_test(NAME python_interop_14 COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_SOURCE_DIR}/tests/interop.py" --cli "$<TARGET_FILE:huf_cli>"
        --reference "${HUF_PYTHON_REFERENCE}" --matrix)
    set_tests_properties(python_interop_14 PROPERTIES TIMEOUT 180)
else()
    message(WARNING "Python reference not found: interoperability test is unavailable.")
endif()
