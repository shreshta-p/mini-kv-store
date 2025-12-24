# Mini Distributed Key-Value Store

High-performance distributed key-value store implementing core systems programming concepts in C++17.

## What It Does

- Thread-safe key-value storage with concurrent client handling via thread pool
- Durable persistence using memory-mapped write-ahead log (WAL) with crash recovery
- TCP-based text protocol for easy testing and debugging
- Multi-node replication with synchronous fan-out from primary node

## Architecture / Key Components

```
┌──────────────┐   TCP    ┌───────────────┐           ┌──────────────┐
│   Client 1   │ ───────> │  TCP Server   │ --------> │  Thread Pool │
└──────────────┘   5001   │  (POSIX)      │           │  (4 workers) │
                           └───────────────┘           └──────┬───────┘
┌──────────────┐                                             │
│   Client 2   │                                             v
└──────────────┘                                    ┌────────────────┐
                                                    │  In-Memory Map │
┌──────────────┐                                   │  (mutex-locked)│
│   Client N   │                                   └────────┬───────┘
└──────────────┘                                            │
                                                            v
┌──────────────┐   Replication    ┌─────────────────────────────────┐
│   Peer Node  │ <───────────────┤  Memory-Mapped WAL (append-only)│
└──────────────┘                  │  [op][key_len][val_len][data]   │
                                  └─────────────────────────────────┘
```

**Core Components:**

- **TCP Server**: POSIX socket server accepting connections and dispatching to thread pool
- **Thread Pool**: Fixed-size worker pool (std::thread, std::mutex, std::condition_variable)
- **In-Memory Store**: unordered_map protected by single mutex for simplicity
- **WAL (Write-Ahead Log)**: Memory-mapped append-only log with msync() for durability
- **Replication**: Best-effort synchronous fan-out from primary to peer nodes

**Protocol**: Simple line-based text commands over TCP:
- `PUT <key> <value>` - Store key-value pair
- `GET <key>` - Retrieve value
- `DEL <key>` - Delete key

Responses: `OK`, `VALUE <value>`, `NOTFOUND`, `ERR <message>`

## Tech Stack

- **Language**: C++17
- **Concurrency**: std::thread, std::mutex, std::condition_variable
- **Persistence**: mmap(), msync() (POSIX)
- **Networking**: POSIX sockets (TCP)
- **Build System**: CMake 3.10+
- **Containerization**: Docker, Docker Compose
- **Platforms**: Linux, macOS, Windows (with POSIX headers)

## Prerequisites

### For Docker (Recommended)
```bash
docker --version  # Requires Docker 20.10+
docker compose version  # Requires Docker Compose 1.29+
```

### For Local Build
- C++17 compiler (GCC 7+, Clang 5+, MSVC 2017+)
- CMake 3.10+
- POSIX-compliant system or Windows with appropriate headers
- pthread library

Install dependencies on Ubuntu:
```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake
```

## Quickstart

### Option 1: Docker Compose (3-node cluster)

```bash
# Build and start 3-node cluster
docker compose up --build

# In a separate terminal, test with netcat
echo "PUT test value123" | nc localhost 5001
echo "GET test" | nc localhost 5001

# Verify replication: write to node1, read from node2
echo "PUT replicated data" | nc localhost 5001
echo "GET replicated" | nc localhost 5002

# Stop cluster
docker compose down
```

**Ports:**
- Node 1 (primary): 5001 (replicates to nodes 2 and 3)
- Node 2: 5002
- Node 3: 5003

### Option 2: Local Build

```bash
# Build
mkdir build && cd build
cmake ..
make -j$(nproc)

# Run single node
./kvstore --port 5001 --data /tmp/data.db

# In another terminal, test
echo "PUT user alice" | nc localhost 5001
echo "GET user" | nc localhost 5001
```

## Configuration

### Environment Variables

| Variable | Default | Description |
|----------|---------|-------------|
| `PORT` | `5001` | TCP port to listen on |
| `DATA_PATH` | `/data/data.db` | Path to memory-mapped WAL file |
| `PEERS` | (empty) | Comma-separated list of peer hosts:ports for replication |

### Command-Line Arguments

```bash
./kvstore --port <port> --data <path>
```

**Example with replication:**
```bash
# Node 1 (primary)
PORT=5001 DATA_PATH=/tmp/node1.db PEERS=localhost:5002,localhost:5003 ./kvstore

# Node 2 (replica)
PORT=5002 DATA_PATH=/tmp/node2.db ./kvstore

# Node 3 (replica)
PORT=5003 DATA_PATH=/tmp/node3.db ./kvstore
```

## How to Run Tests

### Manual Testing

```bash
# Start cluster
docker compose up -d

# Connect with netcat
nc localhost 5001
```

Commands to try:
```
PUT user1 alice
PUT user2 bob
GET user1
DEL user1
GET user1
```

### Test Persistence (WAL Replay)

```bash
# Insert data
echo "PUT test value123" | nc localhost 5001

# Restart node1
docker compose restart node1

# Verify data persisted
echo "GET test" | nc localhost 5001
# Expected: VALUE value123
```

### Test Replication

```bash
# Write to primary (node1)
echo "PUT replicated data" | nc localhost 5001

# Read from replica (node2)
echo "GET replicated" | nc localhost 5002
# Expected: VALUE data

# Read from replica (node3)
echo "GET replicated" | nc localhost 5003
# Expected: VALUE data
```

### Automated Seeding

```bash
chmod +x scripts/seed.sh
./scripts/seed.sh localhost 5001
```

## Project Structure

```
mini-kv-store/
├── CMakeLists.txt           # Build configuration
├── Dockerfile               # Multi-stage Docker build
├── docker-compose.yml       # 3-node cluster orchestration
├── README.md                # This file
├── src/
│   ├── server.cpp           # Main server, TCP handling, replication
│   ├── thread_pool.h        # Fixed-size worker thread pool
│   ├── mmap_store.h         # Memory-mapped WAL implementation
│   ├── protocol.h           # Command parser and response formatter
│   └── wal_reader.cpp       # Utility to inspect WAL files
├── scripts/
│   └── seed.sh              # Automated test data seeding
├── dump_keys.ps1            # PowerShell: dump all keys from node
├── interactive.ps1          # PowerShell: interactive REPL
├── load_data.ps1            # PowerShell: load test data
├── test.ps1                 # PowerShell: automated tests
├── test_replication.ps1     # PowerShell: replication tests
└── view_wal.ps1             # PowerShell: view WAL contents
```

## Troubleshooting

### Docker build fails

**Error**: `Cannot connect to the Docker daemon`
**Fix**: Ensure Docker Desktop is running:
```bash
docker ps
```

### Port already in use

**Error**: `bind: address already in use`
**Fix**: Kill process using port or change PORT environment variable:
```bash
# Linux/Mac
lsof -ti:5001 | xargs kill -9

# Windows PowerShell
Get-Process -Id (Get-NetTCPConnection -LocalPort 5001).OwningProcess | Stop-Process

# Or use different port
PORT=5010 ./kvstore --data /tmp/data.db
```

### Connection refused

**Error**: `nc: connect to localhost port 5001 (tcp) failed: Connection refused`
**Fix**: Ensure server is running and listening:
```bash
docker compose ps
# Or for local build
ps aux | grep kvstore
```

### WAL corruption after crash

**Error**: `[ERR] WAL read failed`
**Fix**: Delete corrupted WAL file (data will be lost):
```bash
rm /tmp/data.db
# Or in Docker
docker compose down -v  # Remove volumes
```

### Replication not working

**Error**: Writes to node1 don't appear on node2/node3
**Fix**: Verify PEERS environment variable and network connectivity:
```bash
docker compose logs node1 | grep REPL
# Should show: [INIT] Replication peers: node2:5002 node3:5003
```

## Roadmap / Future Improvements

- Implement WAL compaction and snapshotting to prevent unbounded growth
- Add async replication with retry queue for better performance
- Replace single mutex with fine-grained locking or lock-free structures
- Add CRC32 checksums for WAL integrity detection
- Implement binary protocol (e.g., Protocol Buffers) for efficiency
- Add consistent hashing for sharding across multiple nodes
- Support read replicas for horizontal read scaling
- Implement Raft or Paxos consensus for strong consistency
- Add Bloom filters for faster negative lookups
- Implement batched writes to reduce fsync() overhead
- Add TLS/SSL support for encrypted connections
- Create comprehensive benchmark suite with performance metrics

## License

MIT
