find_package(Catch2 3 CONFIG REQUIRED)

add_executable(search_tests
    text_processor_test.cpp
    search_engine_test.cpp
    snippet_test.cpp
    inverted_index_test.cpp
    vector_index_test.cpp
)
target_link_libraries(search_tests PRIVATE
    search_core
    Catch2::Catch2WithMain
)

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(search_tests PRIVATE
        -finput-charset=UTF-8 -fexec-charset=UTF-8
    )
elseif(MSVC)
    target_compile_options(search_tests PRIVATE /utf-8)
endif()

include(Catch)
catch_discover_tests(search_tests DISCOVERY_MODE PRE_TEST)

