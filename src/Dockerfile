##################################################
# Section 1: Build the application
FROM ubuntu:24.04 as builder
MAINTAINER Georgi Penchev guspenge@student.gu.se

RUN apt-get update -y && \
    apt-get upgrade -y && \
    apt-get dist-upgrade -y

RUN apt-get install -y --no-install-recommends \
        cmake \
        build-essential

ADD . /opt/sources
WORKDIR /opt/sources

RUN cd /opt/sources && \
    mkdir build && \
    cd build && \
    cmake -D CMAKE_BUILD_TYPE=Release .. && \
    make && make test && cp hello-world /tmp

##################################################
# Section 2: Bundle the application.
FROM ubuntu:24.04
MAINTAINER Georgi Penchev guspenge@student.gu.se

RUN apt-get update -y && \
    apt-get upgrade -y && \
    apt-get dist-upgrade -y

WORKDIR /opt
COPY --from=builder /tmp/hello-world .
ENTRYPOINT ["/opt/hello-world"]