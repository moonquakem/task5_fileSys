#ifndef FS_H
#define FS_H

#include "disk.h"
#include <string>
#include <vector>
#include <ctime>
#include <cstdint>

#define FS_MAGIC 0x1234
#define MAX_OPEN_FILES 10
#define FREE 0
#define BUSY 1

// FAT 状态定义
#define END 0xFFFF
#define FREE_BLOCK 0x0000

// FCB (File Control Block) - 32 Bytes
#pragma pack(push, 1)
struct FCB {
    char filename[8];
    char exname[3];
    uint8_t attribute;       // 0: dir, 1: file
    uint16_t time;
    uint16_t date;
    uint16_t first;          // 起始盘块号
    uint32_t length;         // 文件长度
    char free;               // 0: 空闲, 1: 已分配
    char reserved[9];        // 填充到 32 字节，避免结构体尺寸依赖平台
};
#pragma pack(pop)

// USEROPEN (打开文件表项)
struct USEROPEN {
    FCB fcb;
    char dir[80];            // 文件的绝对路径
    int count;               // 读写指针（当前位置）
    char fcbstate;           // 是否修改过 (1:是, 0:否)
    char topenfile;          // 0: 空闲, 1: 已占用
};

class FileSystem {
public:
    FileSystem();
    void my_format(Disk& disk);
    bool my_mount(Disk& disk);
    
    void my_ls();
    void my_mkdir(const std::string& name);
    void my_rmdir(const std::string& name);
    void my_cd(const std::string& name);
    void my_create(const std::string& name);
    int  my_open(const std::string& name);
    void my_close(int fd);
    int  my_write(int fd, const std::string& content, int mode); // 0: truncated, 1: append
    int  my_read(int fd, int len);
    void my_rm(const std::string& name);
    void my_exitsys();

    std::string getCurrentPath() { return openFileList[currFd].dir; }

private:
    Disk* currentDisk;
    unsigned short fat[Disk::TOTAL_BLOCKS];
    USEROPEN openFileList[MAX_OPEN_FILES];
    int currFd; // 当前目录的 fd (在 openFileList 中)

    int findFreeBlock();
    int findFreeOpenSlot();
    void saveFat();
    void saveFCB(int blockId, const FCB* fcbs);
    
    unsigned short getTime();
    unsigned short getDate();
};

#endif
