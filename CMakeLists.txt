cmake_minimum_required(VERSION 3.20)
project(BelhavenBlade VERSION 0.1.0 LANGUAGES CXX)

option(BELHAVENBLADE_BUILD_TESTS "Build BelhavenBlade tests" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)

add_library(belhavenblade_core
  src/util.cpp
  src/scope.cpp
  src/store.cpp
  src/registry.cpp
  src/runner.cpp
  src/server.cpp
)
target_include_directories(belhavenblade_core PUBLIC src third_party)
target_link_libraries(belhavenblade_core PUBLIC Threads::Threads)

if(MSVC)
  target_compile_options(belhavenblade_core PRIVATE /W4 /permissive- /EHsc)
  target_compile_definitions(belhavenblade_core PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
else()
  target_compile_options(belhavenblade_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

if(WIN32)
  target_link_libraries(belhavenblade_core PUBLIC ws2_32)
endif()

add_executable(belhavenblade src/main.cpp)
target_link_libraries(belhavenblade PRIVATE belhavenblade_core)

install(TARGETS belhavenblade RUNTIME DESTINATION bin BUNDLE DESTINATION bin)
install(DIRECTORY adapters/ DESTINATION share/belhavenblade/adapters FILES_MATCHING PATTERN "*.json")
install(DIRECTORY config/ DESTINATION share/belhavenblade/config)
install(DIRECTORY examples/ DESTINATION share/belhavenblade/examples)
install(DIRECTORY docs/ DESTINATION share/belhavenblade/docs)
install(FILES README.md LICENSE SECURITY.md CHANGELOG.md ROADMAP.md THIRD_PARTY_NOTICES.md SBOM.spdx.json
        DESTINATION share/belhavenblade)
install(FILES third_party/json.LICENSE third_party/httplib.LICENSE
        DESTINATION share/belhavenblade/third_party)
install(PROGRAMS completions/belhavenblade.bash DESTINATION share/bash-completion/completions RENAME belhavenblade)

if(BELHAVENBLADE_BUILD_TESTS)
  include(CTest)
  add_executable(belhavenblade_unit_tests tests/unit_tests.cpp)
  target_link_libraries(belhavenblade_unit_tests PRIVATE belhavenblade_core)
  target_compile_definitions(belhavenblade_unit_tests PRIVATE BELHAVENBLADE_TEST_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME unit COMMAND belhavenblade_unit_tests)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME mcp_integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration_test.py $<TARGET_FILE:belhavenblade> ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(mcp_integration PROPERTIES TIMEOUT 90)
  endif()
endif()
