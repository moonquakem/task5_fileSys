#include "disk.h"
#include <iostream>
#include <cstring>

Disk::Disk() {}

Disk::~Disk() {
    close();
}

bool Disk::open(const std::string& filename) {
    this->filename = filename;
    diskFile.open(filename, std::ios::in | std::ios::out | std::ios::binary);
    
    if (!diskFile.is_open()) {
        // Create new disk file if it doesn't exist
        std::ofstream newFile(filename, std::ios::binary);
        char* zeroBlock = new char[BLOCK_SIZE];
        std::memset(zeroBlock, 0, BLOCK_SIZE);
        for (int i = 0; i < TOTAL_BLOCKS; ++i) {
            newFile.write(zeroBlock, BLOCK_SIZE);
        }
        delete[] zeroBlock;
        newFile.close();
        
        diskFile.open(filename, std::ios::in | std::ios::out | std::ios::binary);
    }
    
    return diskFile.is_open();
}

bool Disk::readBlock(int blockId, char* buffer) {
    if (blockId < 0 || blockId >= TOTAL_BLOCKS) return false;
    diskFile.seekg(blockId * BLOCK_SIZE);
    diskFile.read(buffer, BLOCK_SIZE);
    return true;
}

bool Disk::writeBlock(int blockId, const char* buffer) {
    if (blockId < 0 || blockId >= TOTAL_BLOCKS) return false;
    diskFile.seekp(blockId * BLOCK_SIZE);
    diskFile.write(buffer, BLOCK_SIZE);
    diskFile.flush();
    return true;
}

void Disk::close() {
    if (diskFile.is_open()) {
        diskFile.close();
    }
}
