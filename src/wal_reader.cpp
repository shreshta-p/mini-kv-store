#include <iostream>
#include <fstream>
#include <cstring>
#include <cstdint>
#include <iomanip>

// WAL record format: [op:1][key_len:4][val_len:4][key_bytes...][val_bytes...]
// op: 'P' = PUT, 'D' = DEL

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <wal_file>" << std::endl;
        return 1;
    }

    std::ifstream file(argv[1], std::ios::binary);
    if (!file) {
        std::cerr << "Error: Cannot open file " << argv[1] << std::endl;
        return 1;
    }

    // Get file size
    file.seekg(0, std::ios::end);
    size_t file_size = file.tellg();
    file.seekg(0, std::ios::beg);

    if (file_size == 0) {
        std::cout << "WAL file is empty (no records)" << std::endl;
        return 0;
    }

    std::cout << "========================================" << std::endl;
    std::cout << "WAL File: " << argv[1] << std::endl;
    std::cout << "File Size: " << file_size << " bytes" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    int record_count = 0;
    size_t offset = 0;
    size_t null_region_start = 0;
    bool in_null_region = false;

    while (offset < file_size) {
        // Check if we have enough bytes for header
        if (offset + 9 > file_size) {
            break;
        }

        // Read operation type
        char op;
        file.read(&op, 1);

        // If we hit null bytes, skip ahead to find more data
        if (op == '\0') {
            if (!in_null_region) {
                null_region_start = offset;
                in_null_region = true;
            }

            offset++;
            file.seekg(offset);

            // Skip large null regions (1MB at a time for efficiency)
            if (offset - null_region_start > 1000 && (offset % 1048576) == 0) {
                // Fast skip: jump ahead 1MB and check
                offset += 1048576;
                if (offset >= file_size) break;
                file.seekg(offset);
            }
            continue;
        }

        if (in_null_region) {
            std::cout << "... skipped null region from " << null_region_start
                      << " to " << offset << " ..." << std::endl << std::endl;
            in_null_region = false;
        }

        // Read lengths
        uint32_t key_len, val_len;
        file.read(reinterpret_cast<char*>(&key_len), 4);
        file.read(reinterpret_cast<char*>(&val_len), 4);

        // Sanity check: if lengths are suspiciously large, we've hit garbage data
        if (key_len > 10000 || val_len > 1000000) {
            std::cerr << "Warning: Suspicious record size at offset " << offset << ", stopping" << std::endl;
            break;
        }

        // Check if we have enough bytes for data
        if (offset + 9 + key_len + val_len > file_size) {
            std::cerr << "Warning: Incomplete record data at offset " << offset << std::endl;
            break;
        }

        // Read key
        std::string key(key_len, '\0');
        file.read(&key[0], key_len);

        // Read value
        std::string value(val_len, '\0');
        file.read(&value[0], val_len);

        // Display record
        record_count++;
        std::cout << "Record #" << record_count
                  << " [Offset: " << offset << "]" << std::endl;
        std::cout << "  Operation: " << (op == 'P' ? "PUT" : op == 'D' ? "DEL" : "UNKNOWN")
                  << " (" << op << ")" << std::endl;
        std::cout << "  Key Length: " << key_len << std::endl;
        std::cout << "  Val Length: " << val_len << std::endl;
        std::cout << "  Key: \"" << key << "\"" << std::endl;

        if (op == 'P') {
            std::cout << "  Value: \"" << value << "\"" << std::endl;
        } else if (op == 'D') {
            std::cout << "  Value: (deleted)" << std::endl;
        }

        std::cout << std::endl;

        offset += 9 + key_len + val_len;
    }

    std::cout << "========================================" << std::endl;
    std::cout << "Total Records: " << record_count << std::endl;
    std::cout << "========================================" << std::endl;

    return 0;
}
