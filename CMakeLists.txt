cmake_minimum_required(VERSION 3.21)

project(GoldSrcExt VERSION 0.1.0 LANGUAGES CXX)

add_library(goldsrcext_headers INTERFACE)
add_library(GoldSrcExt::Headers ALIAS goldsrcext_headers)

target_include_directories(goldsrcext_headers INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_compile_features(goldsrcext_headers INTERFACE cxx_std_17)

option(GOLDSRCEXT_BUILD_TESTS "Build GoldSrcExt standalone unit tests" ${PROJECT_IS_TOP_LEVEL})

if(GOLDSRCEXT_BUILD_TESTS)
    include(CTest)

    add_executable(goldsrcext_test_hookchain tests/test_hookchain.cpp)
    target_link_libraries(goldsrcext_test_hookchain PRIVATE GoldSrcExt::Headers)
    if(MSVC)
        target_compile_options(goldsrcext_test_hookchain PRIVATE /W4 /WX)
    else()
        target_compile_options(goldsrcext_test_hookchain PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    add_test(NAME goldsrcext_test_hookchain COMMAND goldsrcext_test_hookchain)

    if(NOT MSVC)
        add_executable(goldsrcext_test_hookchain_noexcept_nortti tests/test_hookchain.cpp)
        target_link_libraries(goldsrcext_test_hookchain_noexcept_nortti PRIVATE GoldSrcExt::Headers)
        target_compile_options(goldsrcext_test_hookchain_noexcept_nortti PRIVATE
            -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-rtti
        )
        add_test(NAME goldsrcext_test_hookchain_noexcept_nortti COMMAND goldsrcext_test_hookchain_noexcept_nortti)
    endif()
endif()
