cmake_minimum_required(VERSION 3.2)

project(2025-group1)

set(OPENDLV_STANDARD_MESSAGE_SET opendlv-standard-message-set-v0.9.6.odvd)

set(CLUON_COMPLETE cluon-complete-v0.0.127.hpp)

################################################################################
# Set the search path for .cmake files.
set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}" ${CMAKE_MODULE_PATH})

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Option to enable coverage reporting
option(ENABLE_COVERAGE "Enable coverage reporting" OFF)

# Static linking flag to eliminate runtime dependencies
# This is also implemented in the dockerfile, but also needs to be changed here in order to work
# This is where I found the resource to make that happen: https://cmake.org/cmake/help/latest/variable/CMAKE_EXE_LINKER_FLAGS.html
# The main idea is that by using static linking, we basically eliminate the need for runtime dependencies which greatly will help reduce the size of the final
# output.
set(CMAKE_EXE_LINKER_FLAGS "-static-libgcc -static-libstdc++")

# Also this same resource that is linked in the Dockerfile, can be used here as well to tweak the CMake Flag to allow all optimization and disable assertions in the code
# Here is the resource again: https://cmake.org/cmake/help/latest/envvar/CXXFLAGS.html
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} \
    -D_XOPEN_SOURCE=700 \
    -D_FORTIFY_SOURCE=2 \
    -O2 \
    -fstack-protector \
    -fomit-frame-pointer \
    -pipe \
    -Weffc++ \
    -Wall -Wextra -Wshadow -Wdeprecated \
    -Wdiv-by-zero -Wfloat-equal -Wfloat-conversion -Wsign-compare -Wpointer-arith \
    -Wuninitialized -Wunreachable-code \
    -Wunused -Wunused-function -Wunused-label -Wunused-parameter -Wunused-but-set-parameter -Wunused-but-set-variable \
    -Wunused-value -Wunused-variable -Wunused-result \
    -Wmissing-field-initializers -Wmissing-format-attribute -Wmissing-include-dirs -Wmissing-noreturn")
# Threads are necessary for linking the resulting binaries as the network communication is running inside a thread.
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# Add coverage flags if ENABLE_COVERAGE is ON
if(ENABLE_COVERAGE)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} --coverage -fprofile-arcs -ftest-coverage -fno-inline -fno-inline-small-functions -fno-default-inline")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --coverage")
endif()

add_executable(hello-world helloworld.cpp PrimeChecker.cpp)

enable_testing()
add_executable(hello-world-Runner TestPrimeChecker.cpp PrimeChecker.cpp)

# Add coverage flags to test executable if ENABLE_COVERAGE is ON
if(ENABLE_COVERAGE)
    target_link_libraries(hello-world-Runner gcov)
endif()

add_test(NAME Test1 COMMAND hello-world-Runner)