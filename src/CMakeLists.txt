cmake_minimum_required(VERSION 3.15)

project(MTBE)

set(CMAKE_CXX_STANDARD 17)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

# RELIC does not ship a CMake package; locate it directly.
# Pass -DRELIC_ROOT=<install prefix> if it is not in a default location.
find_path(RELIC_INCLUDE_DIR relic/relic.h HINTS ${RELIC_ROOT}/include)
find_library(RELIC_LIBRARY NAMES relic_s relic HINTS ${RELIC_ROOT}/lib)
if(NOT RELIC_INCLUDE_DIR OR NOT RELIC_LIBRARY)
    message(FATAL_ERROR "RELIC not found. Set -DRELIC_ROOT=...")
endif()
set(RELIC_INCLUDE_DIRS ${RELIC_INCLUDE_DIR})
set(RELIC_LIBRARIES ${RELIC_LIBRARY})
if(WIN32)
    list(APPEND RELIC_LIBRARIES advapi32 bcrypt)
endif()

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${RELIC_INCLUDE_DIRS}
)

add_executable(mtbe

    main.cpp

    setup.cpp

    keygen.cpp

    encrypt.cpp

    decrypt.cpp

    recover.cpp

    polynomial.cpp

    hash.cpp

    utils.cpp
)

target_link_libraries(
    mtbe
    ${RELIC_LIBRARIES}
)

# Benchmark (Table 4)
add_executable(bench_mtbe
    bench_mtbe.cpp setup.cpp keygen.cpp encrypt.cpp decrypt.cpp recover.cpp
    polynomial.cpp hash.cpp utils.cpp)
target_link_libraries(bench_mtbe ${RELIC_LIBRARIES})

set_target_properties(mtbe bench_mtbe PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/bin)
