# Stage 1: Build environment
FROM registry.git.chalmers.se/courses/dit638/students/2025-group-01/alpine:3.19 AS builder
LABEL maintainer="Georgi Penchev guspenge@student.gu.se"

RUN apk add --no-cache \
    cmake \
    g++ \
    make \
    musl-dev \
    opencv-dev

COPY . /opt/sources
WORKDIR /opt/sources

RUN mkdir -p build && \
    cd build && \
    cmake -DCMAKE_BUILD_TYPE=MinSizeRel .. && \
    make && \
    strip -s template-opencv

# Stage 2: Create runtime image (using minimal Alpine)
FROM registry.git.chalmers.se/courses/dit638/students/2025-group-01/alpine:3.19
LABEL maintainer="Georgi Penchev guspenge@student.gu.se"

# Install runtime dependencies for OpenCV
RUN apk add --no-cache libstdc++ libgcc opencv

# Copy the built executable
COPY --from=builder /opt/sources/build/template-opencv /app/template-opencv

# Set the entrypoint
ENTRYPOINT ["/app/template-opencv"]
