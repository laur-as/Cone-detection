cmake_minimum_required(VERSION 3.2)
project(helloworld)
set(CMAKE_CXX_STANDARD 11)

add_executable(hello-world helloworld.cpp PrimeChecker.cpp)

enable_testing()
add_executable(hello-world-Runner TestPrimeChecker.cpp PrimeChecker.cpp)
add_test(NAME Test1 COMMAND hello-world-Runner)
