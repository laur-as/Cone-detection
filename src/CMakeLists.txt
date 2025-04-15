cmake_micmake_minimum_required(VERSION 3.2)
project(helloworld)
set(CMAKE_CXX_STANDARD 11)

# Option to enable coverage reporting
option(ENABLE_COVERAGE "Enable coverage reporting" OFF)

# Static linking flag to eliminate runtime dependencies
# This is also implemented in the dockerfile, but also needs to be changed here in order to work
# This is where I found the resource to make that happen: https://cmake.org/cmake/help/latest/variable/CMAKE_EXE_LINKER_FLAGS.html
# The main idea is that by using static linking, we basically eliminate the need for runtime dependencies which greatly will help reduce the size of the final
# output.
set(CMAKE_EXE_LINKER_FLAGS "-static")

# Also this same resource that is linked in the Dockerfile, can be used here as well to tweak the CMake Flag to allow all optimization and disable assertions in the code
# Here is the resource again: https://cmake.org/cmake/help/latest/envvar/CXXFLAGS.html
set(CMAKE_CXX_FLAGS_RELEASE "-Os -DNDEBUG")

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

add_test(NAME Test1 COMMAND hello-world-Runner)nimum_required(VERSION 3.2)
project(helloworld)
set(CMAKE_CXX_STANDARD 11)

# Static linking flag to eliminate runtime dependencies
# This is also implemented in the dockerfile, but also needs to be changed here in order to work
# This is where I found the resource to make that happen: https://cmake.org/cmake/help/latest/variable/CMAKE_EXE_LINKER_FLAGS.html
# The main idea is that by using static linking, we basically eliminate the need for runtime dependencies which greatly will help reduce the size of the final
# outputset(CMAKE_EXE_LINKER_FLAGS "-static")

# Also this same resource that is linked in the Dockerfile, can be used here as well to tweak the CMake Flag to allow all optimization and disable assertions in the code
# Here is the resource again: https://cmake.org/cmake/help/latest/envvar/CXXFLAGS.html
set(CMAKE_CXX_FLAGS_RELEASE "-Os -DNDEBUG")

add_executable(hello-world helloworld.cpp PrimeChecker.cpp)

enable_testing()
add_executable(hello-world-Runner TestPrimeChecker.cpp PrimeChecker.cpp)
add_test(NAME Test1 COMMAND hello-world-Runner)
