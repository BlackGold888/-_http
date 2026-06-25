FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        g++ cmake ninja-build pkg-config \
        libboost-dev libboost-system-dev \
        libpqxx-dev libpq5 \
        libsodium-dev \
        nlohmann-json3-dev \
        libspdlog-dev \
        ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY CMakeLists.txt ./
COPY src ./src

RUN cmake -B build -S . -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build -j

EXPOSE 8080
ENTRYPOINT ["/app/build/auth_register_service"]
