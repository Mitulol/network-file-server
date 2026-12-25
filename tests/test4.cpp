/*
 * test4.cpp
 *
 * Similar names: file names that are prefixes of each other, the same name
 * in different directories, and user names that are prefixes of each other.
 * Every lookup and ownership check must compare the whole name.
 *  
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
 * Reads one block as the given user and prints the status, plus
 * the block's text if the read succeeded. 
 */
static void read_and_print(const char* user, const char* path, 
                           unsigned int block) {
    char buf[FS_BLOCKSIZE];
    int status = fs_readblock(user, path, block, buf);
    std::cout << "Read " << path << " as " << user << ": " << status;
    if (status == 0) {
        std::cout << " [" << buf << "]";
    }
    std::cout << std::endl;
}

// Creates names that share prefixes, then checks that creates, reads,
// writes, and deletes only ever touch the exact name or user requested.
int main(int argc, char* argv[]) {
    if (argc != 3) {
        std:: cout << "Error: usage: " << argv[0] << " <server> <serverPort>\n";
        exit(1);
    }
    fs_clientinit(argv[1], atoi(argv[2]));

    char abc_data [FS_BLOCKSIZE] = "data of abc";
    char ab_data[FS_BLOCKSIZE] = "data of ab";
    char abcd_data[FS_BLOCKSIZE] = "data of abcd";
    char ax_data[FS_BLOCKSIZE] = "data of /a/x";
    char bx_data[FS_BLOCKSIZE] = "data of /b/x";
    char u1_data[FS_BLOCKSIZE] = "data of user1";
    char u10_data[FS_BLOCKSIZE] = "data of user10";
    char bad[FS_BLOCKSIZE] = "should never be written";

    // File names that are prefixes of each other
    report("create /abc", fs_create("user1", "/abc", 'f'));
    report("create /ab", fs_create("user1", "/ab", 'f'));
    report("create /abcd", fs_create("user1","/abcd", 'f'));
    report("write /abc", fs_writeblock("user1", "/abc", 0, abc_data));
    report("write /ab", fs_writeblock("user1", "/ab", 0, ab_data));
    report("write /abcd", fs_writeblock("user1", "/abcd", 0, abcd_data));
    read_and_print("user1", "/abc", 0);
    read_and_print("user1", "/ab", 0);
    read_and_print("user1", "/abcd", 0);
    read_and_print("user1", "/a", 0);

    report("delete /ab", fs_delete("user1", "/ab"));
    read_and_print("user1", "/abc", 0);
    read_and_print("user1", "/abcd", 0);
    read_and_print("user1", "/ab", 0);

    // The same name in different directories ("/a" is prefix of "/abc")
    report("create /a", fs_create("user1", "/a", 'd'));
    report("create /b", fs_create("user1", "/b", 'd'));
    report("create /a/x", fs_create("user1", "/a/x", 'f'));
    report("create /b/x", fs_create("user1", "/b/x", 'f'));
    report("write /a/x", fs_writeblock("user1", "/a/x", 0, ax_data));
    report("write /b/x", fs_writeblock("user1", "/b/x", 0, bx_data));
    read_and_print("user1", "/a/x", 0);
    read_and_print("user1", "/b/x", 0);
    report("delete /a/x", fs_delete("user1", "/a/x"));
    read_and_print("user1", "/b/x", 0);
    read_and_print("user1", "/a/x", 0);

    // User names that are prefixes of each other.
    report("create /u1file as user1", fs_create("user1", "/u1file", 'f'));
    report("create /u10file as user10", fs_create("user10", "/u10file", 'f'));
    report("write /u1file", fs_writeblock("user1", "/u1file", 0, u1_data));
    report("write /u10file", fs_writeblock("user10", "/u10file", 0, u10_data));
    read_and_print("user1", "/u10file", 0);
    read_and_print("user10", "/u1file", 0);
    report("user10 write /u1file", fs_writeblock("user10", "/u1file", 0, bad));
    report("user1 write /u10file", fs_writeblock("user1", "/u10file", 0, bad));
    report("user 10 deleted /u1file", fs_delete("user10", "/u1file"));
    report("user 1 deleted /u10file", fs_delete("user1", "/u10file"));
    read_and_print("user1", "/u1file", 0);
    read_and_print("user10", "/u10file", 0);
}