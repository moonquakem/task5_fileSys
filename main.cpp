#include "disk.h"
#include "fs.h"
#include <iostream>
#include <string>
#include <vector>
#include <sstream>

void printHelp() {
    std::cout << "Commands:" << std::endl;
    std::cout << "  my_format           - Format the disk" << std::endl;
    std::cout << "  my_mkdir <name>     - Create a directory" << std::endl;
    std::cout << "  my_rmdir <name>     - Remove an empty directory" << std::endl;
    std::cout << "  my_ls               - List files in current directory" << std::endl;
    std::cout << "  my_cd <name>        - Change directory" << std::endl;
    std::cout << "  my_create <name>    - Create a file" << std::endl;
    std::cout << "  my_open <name>      - Open a file" << std::endl;
    std::cout << "  my_close <fd>       - Close a file" << std::endl;
    std::cout << "  my_write <fd>       - Write to an open file" << std::endl;
    std::cout << "  my_read <fd> <len>  - Read from an open file" << std::endl;
    std::cout << "  my_rm <name>        - Remove a file" << std::endl;
    std::cout << "  my_exitsys          - Exit the system" << std::endl;
}

int main() {
    Disk disk;
    if (!disk.open("disk.img")) {
        std::cerr << "Failed to open disk.img" << std::endl;
        return 1;
    }

    FileSystem fs;
    if (!fs.my_mount(disk)) {
        std::cout << "Disk not formatted. Use 'my_format' to initialize." << std::endl;
    }

    std::string line;
    while (true) {
        std::cout << "FS:" << fs.getCurrentPath() << "> ";
        if (!std::getline(std::cin, line)) break;
        if (line.empty()) continue;

        std::stringstream ss(line);
        std::string cmd;
        ss >> cmd;

        if (cmd == "my_exitsys") {
            fs.my_exitsys();
            break;
        } else if (cmd == "my_format") {
            fs.my_format(disk);
        } else if (cmd == "my_ls") {
            fs.my_ls();
        } else if (cmd == "my_mkdir") {
            std::string name; ss >> name;
            fs.my_mkdir(name);
        } else if (cmd == "my_rmdir") {
            std::string name; ss >> name;
            fs.my_rmdir(name);
        } else if (cmd == "my_cd") {
            std::string name; ss >> name;
            fs.my_cd(name);
        } else if (cmd == "my_create") {
            std::string name; ss >> name;
            fs.my_create(name);
        } else if (cmd == "my_open") {
            std::string name; ss >> name;
            int fd = fs.my_open(name);
            if (fd != -1) std::cout << "File opened. FD: " << fd << std::endl;
            else std::cout << "Failed to open file." << std::endl;
        } else if (cmd == "my_close") {
            int fd; ss >> fd;
            fs.my_close(fd);
        } else if (cmd == "my_write") {
            int fd, mode;
            std::string content;
            ss >> fd >> mode;
            std::getline(ss >> std::ws, content);
            if (content.empty()) {
                 std::cout << "Enter Content: ";
                 std::getline(std::cin >> std::ws, content);
            }
            fs.my_write(fd, content, mode);
        } else if (cmd == "my_read") {
            int fd, len;
            ss >> fd >> len;
            fs.my_read(fd, len);
        } else if (cmd == "my_rm") {
            std::string name; ss >> name;
            fs.my_rm(name);
        } else if (cmd == "help") {
            printHelp();
        } else {
            std::cout << "Unknown command. Type 'help'." << std::endl;
        }
    }

    disk.close();
    return 0;
}
