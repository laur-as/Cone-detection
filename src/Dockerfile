# Stage 1: Build environment
# Here based on reading material and the conversations with the LLM, I knew I need to use a smaller image instead of the Ubuntu one and based on the
# information found on forums such as stack overflow I changed the image to alpine:3.19 as I read positive reviews about it. It is way less in size about 5MB compared to nearly 200MB for the ubunut
# Here is the main resource I used to confirm the LLM's information: https://hub.docker.com/_/alpine
FROM alpine:3.19 as builder
LABEL maintainer="Georgi Penchev guspenge@student.gu.se"

# Install only the essential build dependencies
# Add the no cache command based on the conversations with the LLM, to reduce the amount of leftover layers from previous builds.
# Also implement static linking which is pretty much always combined with multi stage builds to reduce the size of images
# Here are the resources: https://gcc.gnu.org/onlinedocs/gcc/Link-Options.html
RUN apk add --no-cache \
    cmake \
    g++ \
    make \
    musl-dev  # Required for static linking

# Add source files
COPY . /opt/sources
WORKDIR /opt/sources

# Build with optimizations for size
# This multi stage build was also being used before in a way, but from the conversation with LLM, I found this resource:
# https://docs.docker.com/build/building/multi-stage/
# The idea is that in every stage you can only copy the things you need from the previous stage and leave everything else to be scrapped, thus reducing the size of the image
RUN mkdir -p build && \
    cd build && \
    # Based on this resource, found a way to only use the minimum sized build type of Cmake, https://cmake.org/cmake/help/latest/variable/CMAKE_BUILD_TYPE.html
    cmake -DCMAKE_BUILD_TYPE=MinSizeRel .. && \
    make && \
    make test && \
    # Decide to also strip all symbols in the source files, however I am unsure how much of a difference this made.
    # This decision was based on the following resource: https://sourceware.org/binutils/docs/binutils/strip.html
    strip -s hello-world

# Stage 2: Create runtime image 
# Here we use scratch as the main image to reduce size drastically as scratch is the minimal possible size for an image. It makes it so we are completely "barebone",
# using only the files the source code needs.
# Here is the resource where this idea came from: https://docs.docker.com/build/building/base-images/#create-a-simple-parent-image-using-scratch
FROM scratch
LABEL maintainer="Georgi Penchev guspenge@student.gu.se"

# Copy only the compiled binary - nothing else, thus again reducing size 
COPY --from=builder /opt/sources/build/hello-world /

# Set the entrypoint
ENTRYPOINT ["/hello-world"]