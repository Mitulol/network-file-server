// test7.cpp: wrong-kind and missing targets, duplicate creates, and directory delete rules

#include <iostream>
#include <cstdlib>
#include <cstring>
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
 * Creates path with the given type as USER and reports the status.
 */
void do_create(const char* path, char type){
    int status = fs_create(USER, path, type);
    report(std::string("create ") + path + " " + type, status);
}

/*
 * do_write
 *
 * Writes a block filled with fill to path at the given block
 * and reports the status.
 */
void do_write(const char* path, unsigned int block, char fill) {

    char buf[FS_BLOCKSIZE];
    memset(buf, fill, sizeof(buf));
    int status = fs_writeblock(USER, path, block, buf);
    report(std::string("write ") + path + " " + std::to_string(block), status);
} 

/*
 * do_read
 *
 * Reads the given block of path and reports the status.
 * On success it also prints the first byte of the block.
 */
void do_read(const char* path, unsigned int block) {
    char buf[FS_BLOCKSIZE];
    int status = fs_readblock(USER, path, block, buf);
    report(std::string("read ") + path + " " + std::to_string(block), status);
    if (status == 0){
        std::cout << "first byte: " << buf[0] << std::endl;
    }
}

/*
 * do_delete
 *
 * Deletes path as USER and reports the status.
 */
void do_delete(const char* path) {
    int status = fs_delete(USER, path);
    report(std::string("delete ") + path, status);
}

/*
 * main
 *
 * Tests wrong-kind targets, missing paths, duplicate creates and
 * the rules for deleting directories.
 */
int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cout << "usage: " << argv[0] << " <server> <serverPort>" << std::endl;
        exit(1);
    }
    fs_clientinit(argv[1], atoi(argv[2]));

    std::cout << "-- setup --" << std::endl;
    do_create("/d", 'd');
    do_create("/d/f", 'f');
    do_create("/f", 'f');

    std::cout << "-- wrong kind of target --" << std::endl;
    do_write("/d", 0, 'a');
    do_read("/d", 0);
    do_write("/", 0, 'a');
    do_read("/", 0);
    do_create("/f/x", 'f');
    do_create("/d/f/x", 'f');
    do_read("/f", 0);
    do_write("/f", 0, 'b');
    do_read("/f", 0);

    std::cout << "-- missing paths --" << std::endl;
    do_read("/nofile", 0);
    do_write("/nofile", 0, 'c');
    do_delete("/nofile");
    do_create("/nodir/x", 'f');
    do_create("/d/nodir/x", 'f');
    do_read("/nodir/f", 0);
    do_delete("/d/nofile");

    std::cout << "-- duplicate creates --" << std::endl;
    do_create("/d", 'd');
    do_create("/d", 'f');
    do_create("/f", 'd');
    do_create("/d/f", 'f');

    std::cout << "-- deleting directories --" << std::endl;
    do_delete("/d");
    do_delete("/d/f");
    do_delete("/d");
    do_create("/d", 'f');
    do_delete("/f");
    do_read("/f", 0);
    do_create("/f", 'd');
    do_create("/f/g", 'f');
    do_delete("/f");

    return 0;
}