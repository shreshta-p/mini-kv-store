#pragma once

#include <string>
#include <sstream>
#include <vector>

namespace kvstore {

// Command types
enum class CommandType {
    PUT,
    GET,
    DEL,
    UNKNOWN
};

// Parsed command structure
struct Command {
    CommandType type;
    std::string key;
    std::string value;
};

// Protocol parser for line-based commands
class Protocol {
public:
    // Parse a line into a command
    // Returns true if parsing succeeded
    static bool parse(const std::string& line, Command& cmd) {
        std::istringstream iss(line);
        std::string op;

        if (!(iss >> op)) {
            return false;
        }

        if (op == "PUT") {
            cmd.type = CommandType::PUT;
            if (!(iss >> cmd.key >> cmd.value)) {
                return false;
            }
            // Handle multi-word values (rest of line)
            std::string rest;
            if (std::getline(iss, rest) && !rest.empty()) {
                cmd.value += rest;
            }
            return true;
        }
        else if (op == "GET") {
            cmd.type = CommandType::GET;
            if (!(iss >> cmd.key)) {
                return false;
            }
            return true;
        }
        else if (op == "DEL") {
            cmd.type = CommandType::DEL;
            if (!(iss >> cmd.key)) {
                return false;
            }
            return true;
        }

        cmd.type = CommandType::UNKNOWN;
        return false;
    }

    // Format response messages
    static std::string ok() {
        return "OK\n";
    }

    static std::string value(const std::string& val) {
        return "VALUE " + val + "\n";
    }

    static std::string notFound() {
        return "NOTFOUND\n";
    }

    static std::string error(const std::string& msg) {
        return "ERR " + msg + "\n";
    }
};

} // namespace kvstore
