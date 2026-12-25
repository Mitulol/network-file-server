// test8.cpp: deep paths, a second user, freed block reuse, and subdirectory growth and shrink

#include <iostream>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>

#include "fs_client.h"

static const char* USER1 = "user1";
static const char* USER2 = "user2";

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

/*
 * main
 *
 * Tests deep paths, access to a deep path by another user, reuse of freed
 * disk blocks, and direcotry growth and shrink inside a directory.
 */
int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cout << "usage: " << argv[0] << " <server> <serverPort>" << std::endl;
        exit(1);
    }
    fs_clientinit(argv[1], atoi(argv[2]));

    std::cout << "-- deep path --" << std::endl;
    do_create(USER1, "/a", 'd');
    do_create(USER1, "/a/b", 'd');
    do_create(USER1, "/a/b/c", 'd');
    do_create(USER1, "/a/b/c/d", 'd');
    do_create(USER1, "/a/b/c/d/f", 'f');
    do_write(USER1, "/a/b/c/d/f", 0, 'p');
    do_write(USER1, "/a/b/c/d/f", 1, 'q');
    do_read(USER1, "/a/b/c/d/f", 0);
    do_read(USER1, "/a/b/c/d/f", 1);
    do_read(USER1, "/a/b/c/d/f", 2);
    do_delete(USER1, "/a/b/c");

    std::cout << "-- another user on the deep path --" << std::endl;
    do_read(USER2, "/a/b/c/d/f", 0);
    do_write(USER2, "/a/b/c/d/f", 0, 'x');
    do_create(USER2, "/a/x", 'f');
    do_delete(USER2, "/a/b/c/d/f");

    std::cout << "-- reuse of freed blocks --" << std::endl;
    do_create(USER1, "/r1", 'f');
    do_write(USER1, "/r1", 0, 'r');
    do_create(USER1, "/r2", 'f');
    do_write(USER1, "/r2", 0, 's');
    do_delete(USER1, "/r1");
    do_create(USER1, "/r3", 'f');
    do_write(USER1, "/r3", 0, 't');
    do_write(USER1, "/r3", 1, 'u');

    std::cout << "-- subdirectory growth and shrink -- " << std::endl;
    char path[FS_MAXPATHNAME + 1];
    do_create(USER1, "/m", 'd');
    for (int i = 1; i <= 9; i++){
        snprintf(path, sizeof(path), "/m/n%d", i);
        do_create(USER1, path, 'f');
    }
    do_delete(USER1, "/m/n9");
    do_create(USER1, "/m/n9", 'f');
    do_delete(USER1, "/m/n1");
    do_create(USER1, "/m/z1", 'f');

    return 0;
}