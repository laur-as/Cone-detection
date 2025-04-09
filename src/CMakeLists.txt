cmake_minimum_required(VERSION 3.2)
project(helloworld)
set(CMAKE_CXX_STANDARD 11)

include_directories(src)

add_executable(hello-world src/helloworld.cpp src/PrimeChecker.cpp)

enable_testing()
add_executable(hello-world-Runner src/TestPrimeChecker.cpp src/PrimeChecker.cpp)
add_test(NAME Test1 COMMAND hello-world-Runner)