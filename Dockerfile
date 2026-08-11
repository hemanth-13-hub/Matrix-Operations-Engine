# Multi-Stage Dockerfile for C++ Crow Matrix Operations Engine

# ==========================================
# 1. Builder Stage
# ==========================================
FROM ubuntu:22.04 AS builder

# Avoid interactive prompts during apt install
ENV DEBIAN_FRONTEND=noninteractive

# Install g++ compiler and SQLite3 development libraries
RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ \
    make \
    libsqlite3-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

# Copy source code and header dependencies into builder container
COPY . .

# Compile C++ Crow Server with C++17, pthread, and sqlite3
RUN g++ -std=c++17 -O2 server.cpp -o server -lpthread -lsqlite3

# ==========================================
# 2. Runtime Stage (Lightweight Production Image)
# ==========================================
FROM ubuntu:22.04 AS runner

ENV DEBIAN_FRONTEND=noninteractive

# Install runtime SQLite library
RUN apt-get update && apt-get install -y --no-install-recommends \
    libsqlite3-0 \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

# Copy compiled executable and frontend template from builder
COPY --from=builder /app/server .
COPY --from=builder /app/index.html .

# Default fallback port (Render / Heroku / Railway override $PORT automatically)
ENV PORT=18080
EXPOSE 18080

# Run C++ server
CMD ["./server"]
