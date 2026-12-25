// test9.cpp: gap writes, overwriting a middle block, and binary block data.

#include <iostream>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>

#include "fs_client.h"

static const char* USER = "user1";

/*
 * report
 *
 * Prints a label followed by the status of the request it describes
 */
static void report(const std::string& label, int status) {
    std::cout << label << ": " << status << std::endl;
}

/*
 * do_create
 *
 * Creates path with the given type as user and reports the status.
 */
void do_create(const char* user, const char* path, char type){
    int status = fs_create(user, path, type);
    report(std::string(user) + " create " + path + " " + type, status);
}

/*
 * do_write
 *
 * Writes a block filled with fill to path at the given block as user
 * and reports the status.
 */
void do_write(const char* user, const char* path, unsigned int block, 
              char fill) {

    char buf[FS_BLOCKSIZE];
    memset(buf, fill, sizeof(buf));
    int status = fs_writeblock(user, path, block, buf);
    report(std::string(user) + " write " + path + " " + std::to_string(block), 
           status);
} 

/*
 * do_read
 *
 * Reads the given block of path as user and reports the status.
 * On success it also prints the first byte of the block.
 */
void do_read(const char* user, const char* path, unsigned int block) {
    char buf[FS_BLOCKSIZE];
    int status = fs_readblock(user, path, block, buf);
    report(std::string(user) + " read " + path + " " + std::to_string(block), 
           status);
    if (status == 0){
        std::cout << "first byte: " << buf[0] << std::endl;
    }
}

/*
 * do_delete
 *
 * Deletes path as user and reports the status.
 */
void do_delete(const char* user, const char* path) {
    int status = fs_delete(user, path);
    report(std::string(user) + " delete " + path, status);
}