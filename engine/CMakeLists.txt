cmake_minimum_required(VERSION 3.16)
project(puzzle_engine CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra)

add_library(engine_lib STATIC
  src/bigint.cpp
  src/permutation.cpp
  src/word.cpp
  src/json.cpp
  src/puzzle.cpp
  src/chain.cpp
  src/relabeler.cpp
  src/shortener.cpp
  src/peephole.cpp
  src/shortwords.cpp
  src/patterndb.cpp
  src/idastar.cpp
  src/solver.cpp
)
target_include_directories(engine_lib PUBLIC src)

add_executable(engine src/main.cpp)
target_link_libraries(engine engine_lib)

add_executable(engine_tests tests/test_main.cpp)
target_link_libraries(engine_tests engine_lib)
target_compile_definitions(engine_tests PRIVATE TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")

enable_testing()
add_test(NAME engine_tests COMMAND engine_tests)

if(EMSCRIPTEN)
  set_target_properties(engine PROPERTIES SUFFIX ".mjs")
  target_link_options(engine PRIVATE
    "-sMODULARIZE=1" "-sEXPORT_ES6=1" "-sINVOKE_RUN=0"
    "-sEXPORTED_RUNTIME_METHODS=FS,callMain"
    "-sALLOW_MEMORY_GROWTH=1" "-sMAXIMUM_MEMORY=1000MB" "-sSTACK_SIZE=4MB"
    "-sENVIRONMENT=worker,node")
endif()
