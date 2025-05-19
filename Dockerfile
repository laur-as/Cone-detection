FROM ubuntu:20.04

ENV DEBIAN_FRONTEND=noninteractive

# Install only needed packages
RUN apt-get update && apt-get install -y \
    build-essential cmake wget unzip libopencv-dev \
    && apt-get clean && rm -rf /var/lib/apt/lists/*

# Copy source
WORKDIR /opt/sources
COPY . .

# Download LibTorch (shared CPU version, C++11 ABI)
RUN wget https://download.pytorch.org/libtorch/cpu/libtorch-cxx11-abi-shared-with-deps-2.2.2%2Bcpu.zip && \
    unzip libtorch-cxx11-abi-shared-with-deps-2.2.2+cpu.zip -d /opt && \
    rm libtorch-cxx11-abi-shared-with-deps-2.2.2+cpu.zip

ENV Torch_DIR=/opt/libtorch/share/cmake/Torch
ENV LD_LIBRARY_PATH=/opt/libtorch/lib

# Build project
RUN rm -rf build && mkdir build && cd build && \
    cmake -DCMAKE_BUILD_TYPE=Release .. && \
    make -j$(nproc)


CMD ["./build/cone-detector"]
