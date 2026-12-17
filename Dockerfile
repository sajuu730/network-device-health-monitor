FROM debian:bookworm AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ make cmake libboost-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY CMakeLists.txt .
COPY src src
COPY tests tests
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j2 && ctest --test-dir build --output-on-failure
FROM debian:bookworm-slim
COPY --from=build /app/build/collector /app/build/simulator /usr/local/bin/
USER 65534:65534
ENTRYPOINT ["/usr/local/bin/collector"]
