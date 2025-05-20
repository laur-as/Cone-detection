# Stage 1: Build environment
FROM alpine:3.19 as builder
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
    strip -s SteeringController

# Stage 2: Create runtime image (using minimal Alpine)
FROM alpine:3.19
LABEL maintainer="Georgi Penchev guspenge@student.gu.se"

# Install runtime dependencies for OpenCV
RUN apk add --no-cache libstdc++ libgcc opencv

# Copy the built executable
COPY --from=builder /opt/sources/build/SteeringController /app/SteeringController

# Set the entrypoint
ENTRYPOINT ["/app/SteeringController"]
