# Multi-stage build for minimal final image
FROM gcc:11 AS builder

# Install CMake
RUN apt-get update && apt-get install -y cmake && rm -rf /var/lib/apt/lists/*

# Set working directory
WORKDIR /build

# Copy source files
COPY CMakeLists.txt .
COPY src/ ./src/

# Build the project
RUN mkdir -p build && cd build && \
    cmake .. && \
    make -j$(nproc)

# Final image - use same base as builder for compatibility
FROM gcc:11 AS runtime

# Clean up unnecessary build tools to reduce size
RUN apt-get update && \
    apt-get remove -y gcc g++ cpp && \
    apt-get autoremove -y && \
    rm -rf /var/lib/apt/lists/*

# Copy binaries from builder
COPY --from=builder /build/build/kvstore /usr/local/bin/kvstore
COPY --from=builder /build/build/wal_reader /usr/local/bin/wal_reader

# Create data directory
RUN mkdir -p /data

# Set working directory
WORKDIR /data

# Expose default port
EXPOSE 5001

# Run the server
ENTRYPOINT ["/usr/local/bin/kvstore"]
