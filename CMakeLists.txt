cmake_minimum_required(VERSION 3.2)
project(2025-group-1)
set(CMAKE_CXX_STANDARD 14)

set(CMAKE_EXE_LINKER_FLAGS "-static")
set(CMAKE_CXX_FLAGS_RELEASE "-Os -DNDEBUG")

# Set Torch directory if provided
if(NOT DEFINED Torch_DIR)
  set(Torch_DIR "/opt/libtorch/share/cmake/Torch")
endif()
find_package(Torch REQUIRED)

# Find OpenCV
find_package(OpenCV REQUIRED)

# Add executable
add_executable(cone-detector src/main/cone-detector.cpp)

# Link libs
target_link_libraries(cone-detector "${TORCH_LIBRARIES}" ${OpenCV_LIBS})
target_compile_options(cone-detector PRIVATE -Wall -Wextra)
