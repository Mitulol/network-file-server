/*
 * test1.cpp
 *
 * Basic lifecycle: create nested directories and files, grow one file to
 * two blocks, read everything back, then delete bottom-up.
 */

#include <iostream>
#include <cstdlib>
#include "fs_client.h"

/*
 * report
 *
 * Prints a label and the return status of one file server call.
 */
static void report(const char* what, int status) {
    std::cout << what << ": " << status << std::endl;
}

/*
 * read_and_print
 *
 * Reads one block as user1 and prints the status, plus
 * the block's text if the read succeeded. 
 */
static void read_and_print(const char* path, unsigned int block) {
    char buf[FS_BLOCKSIZE];
    int status = fs_readblock("user1", path, block, buf);
    std::cout << "Read " << path << " block " << block << ": " << status;
    if (status == 0) {
        std::cout << " [" << buf << "]";
    }
    std::cout << std::endl;
}

// Creates nested directories and files, grows a file to 
// two blocks, reads everything back, then bottom-up,
// printing every status. 
int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cout << "Error usage: " << argv[0] << " <server> <serverPort>\n";
        exit(1);
    }
    fs_clientinit(argv[1], atoi(argv[2]));

    char a0[FS_BLOCKSIZE] = "a.txt block zero";
    char a1[FS_BLOCKSIZE] = "a.txt block one";
    char b0[FS_BLOCKSIZE] = "b.txt block zero";

    report("create /docs", fs_create("user1", "/docs", 'd'));
    report("create /docs/sub", fs_create("user1", "/docs/sub", 'd'));
    report("create /docs/a.txt", fs_create("user1", "/docs/a.txt", 'f'));
    report("create /docs/sub/b.txt", fs_create("user1", "/docs/sub/b.txt", 'f'));

    report("write a.txt 0", fs_writeblock("user1", "/docs/a.txt", 0, a0));
    report("write a.txt 1", fs_writeblock("user1", "/docs/a.txt", 1, a1));
    report("write b.txt 0", fs_writeblock("user1", "/docs/sub/b.txt", 0, b0));

    read_and_print("/docs/a.txt", 0);
    read_and_print("/docs/a.txt", 1);
    read_and_print("/docs/sub/b.txt", 0);

    report("delete b.txt", fs_delete("user1", "/docs/sub/b.txt"));
    read_and_print("/docs/sub/b.txt", 0);
    report("delete /docs/sub", fs_delete("user1", "/docs/sub"));
    report("delete a.txt", fs_delete("user1", "/docs/a.txt"));
    report("delete /docs", fs_delete("user1", "/docs"));
}