#ifndef DISK_H
#define DISK_H

#include <string>
#include <vector>
#include <fstream>

class Disk {
public:
    static const int BLOCK_SIZE = 4096;
    static const int TOTAL_BLOCKS = 2048; // 2048 * 4KB = 8MB

    Disk();
    ~Disk();

    bool open(const std::string& filename);
    bool readBlock(int blockId, char* buffer);
    bool writeBlock(int blockId, const char* buffer);
    void close();

private:
    std::fstream diskFile;
    std::string filename;
};

#endif
