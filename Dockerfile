FROM ubuntu:24.04

# Install build and runtime dependencies
RUN apt-get update && apt-get install -y \
    build-essential cmake wget unzip ca-certificates \
    libopencv-dev libglib2.0-0t64 libsm6 libxrender1 libxext6 libgtk2.0-dev \
    && rm -rf /var/lib/apt/lists/*

# Set working directory
WORKDIR /opt

# Download and extract LibTorch
RUN wget https://download.pytorch.org/libtorch/cpu/libtorch-cxx11-abi-shared-with-deps-2.2.2%2Bcpu.zip -O libtorch.zip && \
    unzip libtorch.zip -d /opt && rm libtorch.zip

# Set environment variable for Torch
ENV Torch_DIR=/opt/libtorch/share/cmake/Torch
ENV LD_LIBRARY_PATH=/opt/libtorch/lib

# Copy project source into container
WORKDIR /opt/sources
COPY . .

# Build the project
RUN rm -rf build && \
    mkdir -p build && cd build && \
    cmake -DCMAKE_PREFIX_PATH="/opt/libtorch;/usr/lib/x86_64-linux-gnu/cmake/opencv4" .. && \
    make -j$(nproc)

# Set default command to run the application
ENTRYPOINT ["./build/template-opencv"]


