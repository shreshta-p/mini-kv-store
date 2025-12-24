#!/bin/bash

# Seed script for KV Store
# Demonstrates basic operations via netcat

set -e

HOST="${1:-localhost}"
PORT="${2:-5001}"

echo "=========================================="
echo "KV Store Seed Script"
echo "Target: $HOST:$PORT"
echo "=========================================="
echo ""

# Helper function to send command and read response
send_cmd() {
    local cmd="$1"
    echo ">>> $cmd"
    echo "$cmd" | nc -w 1 "$HOST" "$PORT"
    echo ""
}

echo "1. Testing PUT commands..."
send_cmd "PUT user1 alpha"
send_cmd "PUT user2 beta"
send_cmd "PUT user3 gamma"
send_cmd "PUT product:1 laptop"
send_cmd "PUT product:2 keyboard"

echo "2. Testing GET commands..."
send_cmd "GET user1"
send_cmd "GET user2"
send_cmd "GET user3"
send_cmd "GET product:1"
send_cmd "GET product:2"

echo "3. Testing GET for non-existent key..."
send_cmd "GET nonexistent"

echo "4. Testing DEL command..."
send_cmd "DEL user2"

echo "5. Verifying deletion..."
send_cmd "GET user2"

echo "6. Testing more PUT operations..."
send_cmd "PUT config:timeout 30"
send_cmd "PUT config:retries 3"

echo "7. Retrieving config values..."
send_cmd "GET config:timeout"
send_cmd "GET config:retries"

echo ""
echo "=========================================="
echo "Seed script completed!"
echo "=========================================="
