#include "fs.h"
#include <iostream>
#include <cstring>
#include <algorithm>

FileSystem::FileSystem() : currentDisk(nullptr), currFd(0) {
    for (int i = 0; i < MAX_OPEN_FILES; ++i) {
        openFileList[i].topenfile = 0;
        std::memset(openFileList[i].dir, 0, sizeof(openFileList[i].dir));
    }
}

void FileSystem::my_format(Disk& disk) {
    currentDisk = &disk;
    std::memset(fat, 0, sizeof(fat));
    
    fat[0] = fat[1] = fat[2] = fat[3] = END;
    
    const int fcbCount = Disk::BLOCK_SIZE / sizeof(FCB);
    FCB* fcbs = new FCB[fcbCount];
    std::memset(fcbs, 0, sizeof(FCB) * fcbCount);
    
    std::strcpy(fcbs[0].filename, ".");
    fcbs[0].attribute = 0;
    fcbs[0].first = 3;
    fcbs[0].free = 1;
    fcbs[0].time = getTime();
    fcbs[0].date = getDate();
    fcbs[0].length = 0;

    saveFat();
    saveFCB(3, fcbs);
    delete[] fcbs;

    my_mount(disk);
    std::cout << "Format Success." << std::endl;
}

bool FileSystem::my_mount(Disk& disk) {
    currentDisk = &disk;
    char block[Disk::BLOCK_SIZE];
    
    if (!currentDisk->readBlock(1, block)) return false;
    std::memcpy(fat, block, Disk::BLOCK_SIZE);

    if (fat[0] != END) return false;

    FCB* fcbs = new FCB[Disk::BLOCK_SIZE / sizeof(FCB)];
    if (!currentDisk->readBlock(3, (char*)fcbs)) {
        delete[] fcbs;
        return false;
    }
    
    openFileList[0].fcb = fcbs[0];
    std::strcpy(openFileList[0].dir, "/");
    openFileList[0].count = 0;
    openFileList[0].fcbstate = 0;
    openFileList[0].topenfile = 1;
    currFd = 0;

    delete[] fcbs;
    return true;
}

void FileSystem::my_ls() {
    int startBlock = openFileList[currFd].fcb.first;
    FCB* fcbs = new FCB[Disk::BLOCK_SIZE / sizeof(FCB)];
    currentDisk->readBlock(startBlock, (char*)fcbs);
    
    for (int i = 0; i < (int)(Disk::BLOCK_SIZE / sizeof(FCB)); ++i) {
        if (fcbs[i].free == 1) {
            std::cout << (fcbs[i].attribute == 0 ? "DIR" : "FILE") << "\t" 
                      << fcbs[i].filename << "\t" << fcbs[i].length << " bytes" << std::endl;
        }
    }
    delete[] fcbs;
}

void FileSystem::my_mkdir(const std::string& name) {
    int startBlock = openFileList[currFd].fcb.first;
    FCB* fcbs = new FCB[Disk::BLOCK_SIZE / sizeof(FCB)];
    currentDisk->readBlock(startBlock, (char*)fcbs);
    
    int freeIdx = -1;
    for (int i = 0; i < (int)(Disk::BLOCK_SIZE / sizeof(FCB)); ++i) {
        if (fcbs[i].free == 1 && std::string(fcbs[i].filename) == name) {
            std::cout << "Directory already exists." << std::endl;
            delete[] fcbs;
            return;
        }
        if (freeIdx == -1 && fcbs[i].free == 0) freeIdx = i;
    }

    if (freeIdx == -1) {
        std::cout << "Directory full." << std::endl;
        delete[] fcbs;
        return;
    }

    int newBlock = findFreeBlock();
    if (newBlock == -1) {
        delete[] fcbs;
        return;
    }

    std::memset(fcbs[freeIdx].filename, 0, 8);
    std::strncpy(fcbs[freeIdx].filename, name.c_str(), 7);
    fcbs[freeIdx].attribute = 0;
    fcbs[freeIdx].first = newBlock;
    fcbs[freeIdx].length = 0;
    fcbs[freeIdx].free = 1;
    fcbs[freeIdx].time = getTime();
    fcbs[freeIdx].date = getDate();

    saveFCB(startBlock, fcbs);

    const int fcbCount = Disk::BLOCK_SIZE / sizeof(FCB);
    FCB* subFcbs = new FCB[fcbCount];
    std::memset(subFcbs, 0, sizeof(FCB) * fcbCount);
    
    std::strcpy(subFcbs[0].filename, ".");
    subFcbs[0].attribute = 0;
    subFcbs[0].first = newBlock;
    subFcbs[0].free = 1;
    subFcbs[0].time = fcbs[freeIdx].time;
    subFcbs[0].date = fcbs[freeIdx].date;

    std::strcpy(subFcbs[1].filename, "..");
    subFcbs[1] = openFileList[currFd].fcb;
    std::strcpy(subFcbs[1].filename, "..");

    saveFCB(newBlock, subFcbs);
    
    fat[newBlock] = END;
    saveFat();
    
    delete[] fcbs;
    delete[] subFcbs;
}

void FileSystem::my_rmdir(const std::string& name) {
    if (name == "." || name == "..") return;

    int parentBlock = openFileList[currFd].fcb.first;
    FCB* parentFcbs = new FCB[Disk::BLOCK_SIZE / sizeof(FCB)];
    currentDisk->readBlock(parentBlock, (char*)parentFcbs);
    
    for (int i = 0; i < (int)(Disk::BLOCK_SIZE / sizeof(FCB)); ++i) {
        if (parentFcbs[i].free == 1 && parentFcbs[i].attribute == 0 && std::string(parentFcbs[i].filename) == name) {
            FCB* subFcbs = new FCB[Disk::BLOCK_SIZE / sizeof(FCB)];
            currentDisk->readBlock(parentFcbs[i].first, (char*)subFcbs);
            int count = 0;
            for (int j = 0; j < (int)(Disk::BLOCK_SIZE / sizeof(FCB)); ++j) if (subFcbs[j].free == 1) count++;
            delete[] subFcbs;

            if (count > 2) {
                std::cout << "Directory not empty." << std::endl;
                delete[] parentFcbs;
                return;
            }
            
            fat[parentFcbs[i].first] = FREE_BLOCK;
            parentFcbs[i].free = 0;
            saveFCB(parentBlock, parentFcbs);
            saveFat();
            delete[] parentFcbs;
            return;
        }
    }
    delete[] parentFcbs;
}

void FileSystem::my_cd(const std::string& name) {
    int startBlock = openFileList[currFd].fcb.first;
    FCB* fcbs = new FCB[Disk::BLOCK_SIZE / sizeof(FCB)];
    currentDisk->readBlock(startBlock, (char*)fcbs);
    
    for (int i = 0; i < (int)(Disk::BLOCK_SIZE / sizeof(FCB)); ++i) {
        if (fcbs[i].free == 1 && fcbs[i].attribute == 0 && std::string(fcbs[i].filename) == name) {
            openFileList[currFd].fcb = fcbs[i];
            if (name == "..") {
                std::string path = openFileList[currFd].dir;
                size_t pos = path.find_last_of('/', path.length() - 2);
                if (pos == std::string::npos) std::strcpy(openFileList[currFd].dir, "/");
                else {
                    std::string newPath = path.substr(0, pos + 1);
                    std::strncpy(openFileList[currFd].dir, newPath.c_str(), 79);
                }
            } else if (name != ".") {
                std::string path = openFileList[currFd].dir;
                if (path != "/") path += "/";
                path += name;
                std::strncpy(openFileList[currFd].dir, path.c_str(), 79);
            }
            delete[] fcbs;
            return;
        }
    }
    std::cout << "Path not found." << std::endl;
    delete[] fcbs;
}

void FileSystem::my_create(const std::string& name) {
    int startBlock = openFileList[currFd].fcb.first;
    FCB* fcbs = new FCB[Disk::BLOCK_SIZE / sizeof(FCB)];
    currentDisk->readBlock(startBlock, (char*)fcbs);
    
    int freeIdx = -1;
    for (int i = 0; i < (int)(Disk::BLOCK_SIZE / sizeof(FCB)); ++i) {
        if (fcbs[i].free == 1 && std::string(fcbs[i].filename) == name) {
            std::cout << "File already exists." << std::endl;
            delete[] fcbs;
            return;
        }
        if (freeIdx == -1 && fcbs[i].free == 0) freeIdx = i;
    }

    if (freeIdx == -1) {
        delete[] fcbs;
        return;
    }

    int newBlock = findFreeBlock();
    if (newBlock == -1) {
        delete[] fcbs;
        return;
    }

    std::memset(fcbs[freeIdx].filename, 0, 8);
    std::strncpy(fcbs[freeIdx].filename, name.c_str(), 7);
    fcbs[freeIdx].attribute = 1;
    fcbs[freeIdx].first = newBlock;
    fcbs[freeIdx].length = 0;
    fcbs[freeIdx].free = 1;
    fcbs[freeIdx].time = getTime();
    fcbs[freeIdx].date = getDate();

    saveFCB(startBlock, fcbs);
    fat[newBlock] = END;
    saveFat();
    delete[] fcbs;
}

int FileSystem::my_open(const std::string& name) {
    int startBlock = openFileList[currFd].fcb.first;
    FCB* fcbs = new FCB[Disk::BLOCK_SIZE / sizeof(FCB)];
    currentDisk->readBlock(startBlock, (char*)fcbs);
    
    for (int i = 0; i < (int)(Disk::BLOCK_SIZE / sizeof(FCB)); ++i) {
        if (fcbs[i].free == 1 && fcbs[i].attribute == 1 && std::string(fcbs[i].filename) == name) {
            int slot = findFreeOpenSlot();
            if (slot == -1) {
                delete[] fcbs;
                return -1;
            }
            openFileList[slot].fcb = fcbs[i];
            std::string path = std::string(openFileList[currFd].dir);
            if (path != "/") path += "/";
            path += name;
            std::strncpy(openFileList[slot].dir, path.c_str(), 79);
            openFileList[slot].count = 0;
            openFileList[slot].topenfile = 1;
            delete[] fcbs;
            return slot;
        }
    }
    delete[] fcbs;
    return -1;
}

void FileSystem::my_close(int fd) {
    if (fd <= 0 || fd >= MAX_OPEN_FILES) return;
    openFileList[fd].topenfile = 0;
}

int FileSystem::my_write(int fd, const std::string& content, int mode) {
    if (fd < 0 || fd >= MAX_OPEN_FILES || openFileList[fd].topenfile == 0) return -1;
    
    USEROPEN& file = openFileList[fd];
    int startBlock = file.fcb.first;
    
    if (mode == 0) { // Truncate
        int curr = fat[startBlock];
        while (curr != END && curr != FREE_BLOCK) {
            int next = fat[curr];
            fat[curr] = FREE_BLOCK;
            curr = next;
        }
        fat[startBlock] = END;
        file.count = 0;
        file.fcb.length = 0;
    } else { // Append
        file.count = file.fcb.length;
    }

    int bytesWritten = 0;
    int contentLen = content.length();
    int currBlock = startBlock;
    
    while (fat[currBlock] != END) currBlock = fat[currBlock];

    int offsetInBlock = file.count % Disk::BLOCK_SIZE;
    char* block = new char[Disk::BLOCK_SIZE];

    while (bytesWritten < contentLen) {
        currentDisk->readBlock(currBlock, block);
        int canWrite = Disk::BLOCK_SIZE - offsetInBlock;
        int toWrite = std::min(canWrite, contentLen - bytesWritten);
        
        std::memcpy(block + offsetInBlock, content.c_str() + bytesWritten, toWrite);
        currentDisk->writeBlock(currBlock, block);
        
        bytesWritten += toWrite;
        file.count += toWrite;
        offsetInBlock = 0;

        if (bytesWritten < contentLen) {
            int nextBlock = findFreeBlock();
            if (nextBlock == -1) break;
            fat[currBlock] = nextBlock;
            fat[nextBlock] = END;
            currBlock = nextBlock;
        }
    }

    file.fcb.length = file.count;
    file.fcbstate = 1;
    saveFat();
    
    int parentBlock = openFileList[currFd].fcb.first;
    FCB* parentFcbs = new FCB[Disk::BLOCK_SIZE / sizeof(FCB)];
    currentDisk->readBlock(parentBlock, (char*)parentFcbs);
    for (int i = 0; i < (int)(Disk::BLOCK_SIZE / sizeof(FCB)); ++i) {
        if (parentFcbs[i].free == 1 && std::string(parentFcbs[i].filename) == file.fcb.filename) {
            parentFcbs[i].length = file.fcb.length;
            break;
        }
    }
    saveFCB(parentBlock, parentFcbs);
    
    delete[] block;
    delete[] parentFcbs;
    return bytesWritten;
}

int FileSystem::my_read(int fd, int len) {
    if (fd < 0 || fd >= MAX_OPEN_FILES || openFileList[fd].topenfile == 0) return -1;
    
    USEROPEN& file = openFileList[fd];
    int toRead = std::min(len, (int)file.fcb.length - file.count);
    if (toRead <= 0) return 0;

    int bytesRead = 0;
    int currBlock = file.fcb.first;
    int skipBlocks = file.count / Disk::BLOCK_SIZE;
    for (int i = 0; i < skipBlocks; ++i) currBlock = fat[currBlock];

    int offset = file.count % Disk::BLOCK_SIZE;
    char* block = new char[Disk::BLOCK_SIZE];

    while (bytesRead < toRead) {
        currentDisk->readBlock(currBlock, block);
        int canRead = Disk::BLOCK_SIZE - offset;
        int currentToRead = std::min(canRead, toRead - bytesRead);
        
        std::cout.write(block + offset, currentToRead);
        bytesRead += currentToRead;
        file.count += currentToRead;
        offset = 0;
        if (bytesRead < toRead) currBlock = fat[currBlock];
    }
    std::cout << std::endl;
    delete[] block;
    return bytesRead;
}

void FileSystem::my_rm(const std::string& name) {
    int parentBlock = openFileList[currFd].fcb.first;
    FCB* parentFcbs = new FCB[Disk::BLOCK_SIZE / sizeof(FCB)];
    currentDisk->readBlock(parentBlock, (char*)parentFcbs);
    
    for (int i = 0; i < (int)(Disk::BLOCK_SIZE / sizeof(FCB)); ++i) {
        if (parentFcbs[i].free == 1 && parentFcbs[i].attribute == 1 && std::string(parentFcbs[i].filename) == name) {
            int curr = parentFcbs[i].first;
            while (curr != END && curr != FREE_BLOCK) {
                int next = fat[curr];
                fat[curr] = FREE_BLOCK;
                curr = next;
            }
            parentFcbs[i].free = 0;
            saveFCB(parentBlock, parentFcbs);
            saveFat();
            delete[] parentFcbs;
            return;
        }
    }
    delete[] parentFcbs;
}

void FileSystem::my_exitsys() {
    saveFat();
}

int FileSystem::findFreeBlock() {
    for (int i = 4; i < Disk::TOTAL_BLOCKS; ++i) {
        if (fat[i] == FREE_BLOCK) return i;
    }
    return -1;
}

int FileSystem::findFreeOpenSlot() {
    for (int i = 1; i < MAX_OPEN_FILES; ++i) {
        if (openFileList[i].topenfile == 0) return i;
    }
    return -1;
}

void FileSystem::saveFat() {
    char block[Disk::BLOCK_SIZE];
    std::memcpy(block, fat, Disk::BLOCK_SIZE);
    currentDisk->writeBlock(1, block);
    currentDisk->writeBlock(2, block);
}

void FileSystem::saveFCB(int blockId, const FCB* fcbs) {
    currentDisk->writeBlock(blockId, (char*)fcbs);
}

unsigned short FileSystem::getTime() {
    time_t now = time(0);
    tm *ltm = localtime(&now);
    return (ltm->tm_hour << 11) | (ltm->tm_min << 5) | (ltm->tm_sec / 2);
}

unsigned short FileSystem::getDate() {
    time_t now = time(0);
    tm *ltm = localtime(&now);
    return ((ltm->tm_year - 80) << 9) | ((ltm->tm_mon + 1) << 5) | ltm->tm_mday;
}
