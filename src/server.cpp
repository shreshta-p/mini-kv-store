#include "protocol.h"
#include "mmap_store.h"
#include "thread_pool.h"

#include <iostream>
#include <string>
#include <cstring>
#include <chrono>
#include <sstream>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
typedef int socklen_t;
#define close closesocket
#else
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#endif

using namespace kvstore;

class KVServer {
private:
    int port_;
    std::string data_path_;
    std::vector<std::string> peers_;

    std::unordered_map<std::string, std::string> store_;
    std::unique_ptr<MmapStore> wal_;
    std::mutex store_mutex_;

    ThreadPool pool_;

    // Parse PEERS environment variable
    std::vector<std::string> parsePeers(const char* peers_env) {
        std::vector<std::string> result;
        if (!peers_env) return result;

        std::string peers_str(peers_env);
        std::istringstream iss(peers_str);
        std::string peer;

        while (std::getline(iss, peer, ',')) {
            if (!peer.empty()) {
                result.push_back(peer);
            }
        }

        return result;
    }

    // Forward command to a peer (best-effort, synchronous)
    void forwardToPeer(const std::string& peer, const std::string& command) {
        size_t colon_pos = peer.find(':');
        if (colon_pos == std::string::npos) return;

        std::string host = peer.substr(0, colon_pos);
        std::string port = peer.substr(colon_pos + 1);

        // Use getaddrinfo for hostname resolution (supports both hostnames and IPs)
        struct addrinfo hints, *result = nullptr;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;

        if (getaddrinfo(host.c_str(), port.c_str(), &hints, &result) != 0) {
            std::cout << "[REPL] Failed to resolve " << peer << std::endl;
            return;
        }

#ifdef _WIN32
        SOCKET sock = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
        if (sock == INVALID_SOCKET) {
            freeaddrinfo(result);
            return;
        }
#else
        int sock = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
        if (sock < 0) {
            freeaddrinfo(result);
            return;
        }
#endif

        // Set timeout
        struct timeval tv;
        tv.tv_sec = 1;
        tv.tv_usec = 0;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tv, sizeof tv);
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&tv, sizeof tv);

        if (connect(sock, result->ai_addr, result->ai_addrlen) == 0) {
            std::string cmd = command + "\n";
            send(sock, cmd.c_str(), cmd.size(), 0);
            std::cout << "[REPL] Forwarded to " << peer << ": " << command << std::endl;
        } else {
            std::cout << "[REPL] Failed to connect to " << peer << std::endl;
        }

        freeaddrinfo(result);
        close(sock);
    }

    // Execute a command
    std::string executeCommand(const Command& cmd) {
        auto start = std::chrono::high_resolution_clock::now();

        std::string response;
        bool should_replicate = false;
        std::string replicate_cmd;

        {
            std::lock_guard<std::mutex> lock(store_mutex_);

            switch (cmd.type) {
                case CommandType::PUT: {
                    store_[cmd.key] = cmd.value;
                    wal_->append('P', cmd.key, cmd.value);

                    auto flush_start = std::chrono::high_resolution_clock::now();
                    wal_->flush();
                    auto flush_end = std::chrono::high_resolution_clock::now();

                    auto flush_us = std::chrono::duration_cast<std::chrono::microseconds>(
                        flush_end - flush_start).count();

                    std::cout << "[CMD] PUT " << cmd.key << " = " << cmd.value
                              << " | WAL bytes: " << wal_->bytesWritten()
                              << " | Flush: " << flush_us << "us" << std::endl;

                    response = Protocol::ok();

                    if (!peers_.empty()) {
                        should_replicate = true;
                        replicate_cmd = "PUT " + cmd.key + " " + cmd.value;
                    }
                    break;
                }

                case CommandType::GET: {
                    auto it = store_.find(cmd.key);
                    if (it != store_.end()) {
                        response = Protocol::value(it->second);
                        std::cout << "[CMD] GET " << cmd.key << " -> " << it->second << std::endl;
                    } else {
                        response = Protocol::notFound();
                        std::cout << "[CMD] GET " << cmd.key << " -> NOTFOUND" << std::endl;
                    }
                    break;
                }

                case CommandType::DEL: {
                    auto it = store_.find(cmd.key);
                    if (it != store_.end()) {
                        store_.erase(it);
                        wal_->append('D', cmd.key, "");

                        auto flush_start = std::chrono::high_resolution_clock::now();
                        wal_->flush();
                        auto flush_end = std::chrono::high_resolution_clock::now();

                        auto flush_us = std::chrono::duration_cast<std::chrono::microseconds>(
                            flush_end - flush_start).count();

                        std::cout << "[CMD] DEL " << cmd.key
                                  << " | WAL bytes: " << wal_->bytesWritten()
                                  << " | Flush: " << flush_us << "us" << std::endl;

                        response = Protocol::ok();

                        if (!peers_.empty()) {
                            should_replicate = true;
                            replicate_cmd = "DEL " + cmd.key;
                        }
                    } else {
                        response = Protocol::notFound();
                        std::cout << "[CMD] DEL " << cmd.key << " -> NOTFOUND" << std::endl;
                    }
                    break;
                }

                default:
                    response = Protocol::error("Unknown command");
                    break;
            }
        }

        // Forward to peers outside the lock
        if (should_replicate) {
            for (const auto& peer : peers_) {
                forwardToPeer(peer, replicate_cmd);
            }
        }

        auto end = std::chrono::high_resolution_clock::now();
        auto duration_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        std::cout << "[PERF] Command completed in " << duration_us << "us" << std::endl;

        return response;
    }

    // Handle a client connection
    void handleClient(int client_sock) {
        std::cout << "[CONN] Connection accepted (fd=" << client_sock << ")" << std::endl;

        char buffer[4096];
        std::string line_buffer;

        while (true) {
            int bytes_read = recv(client_sock, buffer, sizeof(buffer) - 1, 0);
            if (bytes_read <= 0) {
                break;
            }

            buffer[bytes_read] = '\0';
            line_buffer += buffer;

            // Process complete lines
            size_t pos;
            while ((pos = line_buffer.find('\n')) != std::string::npos) {
                std::string line = line_buffer.substr(0, pos);
                line_buffer.erase(0, pos + 1);

                // Trim whitespace
                while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
                    line.pop_back();
                }

                if (line.empty()) continue;

                std::cout << "[RECV] " << line << std::endl;

                Command cmd;
                std::string response;

                if (Protocol::parse(line, cmd)) {
                    response = executeCommand(cmd);
                } else {
                    response = Protocol::error("Parse error");
                    std::cout << "[ERR] Failed to parse: " << line << std::endl;
                }

                send(client_sock, response.c_str(), response.size(), 0);
            }
        }

        close(client_sock);
        std::cout << "[CONN] Connection closed (fd=" << client_sock << ")" << std::endl;
    }

public:
    KVServer(int port, const std::string& data_path, const std::vector<std::string>& peers)
        : port_(port), data_path_(data_path), peers_(peers), pool_(4) {

        std::cout << "[INIT] Starting KV Server on port " << port << std::endl;
        std::cout << "[INIT] Data path: " << data_path << std::endl;

        if (!peers_.empty()) {
            std::cout << "[INIT] Replication peers: ";
            for (const auto& peer : peers_) {
                std::cout << peer << " ";
            }
            std::cout << std::endl;
        }

        // Initialize WAL and replay
        wal_ = std::make_unique<MmapStore>(data_path_);
        wal_->replay(store_);

        std::cout << "[INIT] Server ready with " << store_.size() << " keys" << std::endl;
    }

    void run() {
#ifdef _WIN32
        WSADATA wsa_data;
        if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
            std::cerr << "[ERR] WSAStartup failed" << std::endl;
            return;
        }
#endif

#ifdef _WIN32
        SOCKET server_sock = socket(AF_INET, SOCK_STREAM, 0);
        if (server_sock == INVALID_SOCKET) {
            std::cerr << "[ERR] Failed to create socket" << std::endl;
            WSACleanup();
            return;
        }
#else
        int server_sock = socket(AF_INET, SOCK_STREAM, 0);
        if (server_sock < 0) {
            std::cerr << "[ERR] Failed to create socket" << std::endl;
            return;
        }
#endif

        int opt = 1;
        setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

        struct sockaddr_in addr;
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_port = htons(port_);

        if (bind(server_sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
            std::cerr << "[ERR] Failed to bind to port " << port_ << std::endl;
            close(server_sock);
#ifdef _WIN32
            WSACleanup();
#endif
            return;
        }

        if (listen(server_sock, 10) < 0) {
            std::cerr << "[ERR] Failed to listen" << std::endl;
            close(server_sock);
#ifdef _WIN32
            WSACleanup();
#endif
            return;
        }

        std::cout << "[NET] Listening on port " << port_ << std::endl;

        while (true) {
            struct sockaddr_in client_addr;
            socklen_t client_len = sizeof(client_addr);

#ifdef _WIN32
            SOCKET client_sock = accept(server_sock, (struct sockaddr*)&client_addr, &client_len);
            if (client_sock == INVALID_SOCKET) {
                std::cerr << "[ERR] Accept failed" << std::endl;
                continue;
            }
            int client_sock_int = (int)client_sock;
#else
            int client_sock_int = accept(server_sock, (struct sockaddr*)&client_addr, &client_len);
            if (client_sock_int < 0) {
                std::cerr << "[ERR] Accept failed" << std::endl;
                continue;
            }
#endif

            // Enqueue client handling to thread pool
            pool_.enqueue([this, client_sock_int] {
                handleClient(client_sock_int);
            });
        }

        close(server_sock);
#ifdef _WIN32
        WSACleanup();
#endif
    }
};

int main(int argc, char* argv[]) {
    int port = 5001;
    std::string data_path = "/data/data.db";
    std::vector<std::string> peers;

    // Parse command line arguments
    for (int i = 1; i < argc; i++) {
        std::string arg(argv[i]);
        if (arg == "--port" && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        } else if (arg == "--data" && i + 1 < argc) {
            data_path = argv[++i];
        }
    }

    // Check environment variables
    const char* port_env = std::getenv("PORT");
    if (port_env) {
        port = std::stoi(port_env);
    }

    const char* data_env = std::getenv("DATA_PATH");
    if (data_env) {
        data_path = data_env;
    }

    const char* peers_env = std::getenv("PEERS");
    if (peers_env) {
        std::string peers_str(peers_env);
        std::istringstream iss(peers_str);
        std::string peer;
        while (std::getline(iss, peer, ',')) {
            if (!peer.empty()) {
                peers.push_back(peer);
            }
        }
    }

    KVServer server(port, data_path, peers);
    server.run();

    return 0;
}
