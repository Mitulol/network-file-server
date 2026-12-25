// test6.cpp: file size limit, directory growth, shrink and slot reuse.

#include <iostream>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>

#include "fs_client.h"

static const char* USER = "user1";
static const int NUM_ENTRIES = 20;


/*
 * report
 *
 * Prints a label followed by the status of the request it describes
 */
static void report(const std::string& label, int status) {
    std::cout << label << ": " << status << std::endl;
}

/*
 * make_name
 *
 *  Writes the path "/<prefix><n>"into buf, e.g. "/e7"
 */
static void make_name(char* buf, size_t len, const char* prefix, int n) {
    snprintf(buf, len, "/%s%d", prefix, n);
}


/*
 * write_fill
 *
 * Writes one block of the given path with every byte set to fill.
 * Returns the status from fs_writeblock.
*/
static int write_fill(const char* path, unsigned int block, char fill) {
    char data[FS_BLOCKSIZE];
    memset(data, fill, FS_BLOCKSIZE);
    return fs_writeblock(USER, path, block, data);
}

/*
 * read_report
 *
 * Reads one block and prints the status. On success it also prints
 * the first and last byte of the block.
*/
static void read_report(const std::string& label, const char* path, 
                        unsigned int block) {
    
    char data[FS_BLOCKSIZE];
    memset(data, 0, sizeof(data));
    int status = fs_readblock(USER, path, block, data);
    std::cout << label << ": " << status;
    if (status == 0) {
        std::cout << " [" << data[0] << " " << data[FS_BLOCKSIZE - 1] << "]";
    }
    std::cout << std::endl;
}

/*
 * main
 *
 * Part A fills a file to FS_MAXFILEBLOCKS and tries to go past it.
 * Part B grows the root directory to three blocks, empties the middle
 * block so the directory shrinks, then checks that new entries reuse
 * the lowest unused slots. 
 */
int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "usage: " << argv[0] << " host port" << std::endl;
        return 1;
    }
    fs_clientinit(argv[1], atoi(argv[2]));

    // Part A: a file holds at most FS_MAXFILEBLOCKS blocks
    report("create /big", fs_create(USER, "/big", 'f'));
    int failures = 0;
    for (unsigned int i = 0; i < FS_MAXFILEBLOCKS; i++) {
        if (write_fill("/big", i, static_cast<char>('a' + i % 26)) != 0) {
            failures++;
        }
    }
    std::cout << "appends that failed: " << failures << std::endl;
    report("write /big past max", write_fill("/big", FS_MAXFILEBLOCKS, 'z'));
    report("write /big gap", write_fill("/big", FS_MAXFILEBLOCKS + 2, 'z'));
    report("overwrite last block", write_fill("/big", FS_MAXFILEBLOCKS - 1, 'Z'));
    read_report("read /big block 0", "/big", 0);
    read_report("read /big last block", "/big", FS_MAXFILEBLOCKS - 1);
    read_report("read /big past max", "/big", FS_MAXFILEBLOCKS);

    // PART B: grow the root to three blocks
    char path[FS_MAXPATHNAME + 1];
    for (int i = 1; i <= NUM_ENTRIES; i++) {
        make_name(path, sizeof(path), "e", i);
        report(std::string("create ") + path, fs_create(USER, path, 'f'));
    }

    // Empty the middle directory block (e8 to e15) so it is removed
    for (int i = 8; i <= 15; i++) {
        make_name(path, sizeof(path), "e", i);
        report(std::string("delete ") + path, fs_delete(USER, path));
    }
    report("delete /e8 again", fs_delete(USER, "/e8"));

    report("create /y1", fs_create(USER, "/y1", 'f'));
    report("delete /e1", fs_delete(USER, "/e1"));
    report("create /y2", fs_create(USER, "/y2", 'f'));
    report("create /y2 again", fs_create(USER, "/y2", 'f'));
    report("create /e8", fs_create(USER, "/e8", 'f'));

    return 0;
}