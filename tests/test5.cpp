/*
 * test5.cpp
 *
 * Ownership: two users share the root, but each user's directories and
 * files are private. Other users must be rejected for create, read, write,
 * and delete, including when the owner's directory is only an intermediate 
 * component of the path.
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

// Sets up files and directories for two users, then tries every operation
// as the wrong user, printing every status.
int main(int argc, char* argv[]) {
    if (argc != 3) {
        std:: cout << "Error: usage: " << argv[0] << " <server> <serverPort>\n";
        exit(1);
    }
    fs_clientinit(argv[1], atoi(argv[2]));

    char data1[FS_BLOCKSIZE] = "data of user1";
    char data2[FS_BLOCKSIZE] = "data of user2";
    char bad[FS_BLOCKSIZE] = "should never be written";

    // Both users can create in the root
    report("user1 creates /d1", fs_create("user1", "/d1", 'd'));
    report("user2 creates /d2", fs_create("user2", "/d2", 'd'));
    report("user1 creates /f1", fs_create("user1", "/f1", 'f'));
    report("user2 creates /f2", fs_create("user2", "/f2", 'f'));
    report("user1 writes /f1", fs_writeblock("user1", "/f1", 0, data1));
    report("user2 writes /f2", fs_writeblock("user2", "/f2", 0, data2));

    // Other users cannot create inside someone else's directory
    report("user2 creates /d1/x", fs_create("user2", "/d1/x", 'f'));
    report("user1 creates /d2/x", fs_create("user1", "/d2/x", 'f'));
    report("user1 creates /d1/x", fs_create("user1", "/d1/x", 'f'));
    report("user1 creates /d1/sub", fs_create("user1", "/d1/sub", 'd'));
    report("user1 creates /d1/sub/y", fs_create("user1", "/d1/sub/y", 'f'));
    report("user1 writes /d1/sub/y", fs_writeblock("user1", "/d1/sub/y", 0, data1));

    // Other users cannot touch a file, directly or through its owner's directory
    read_and_print("user2", "/f1", 0);
    report("user2 writes /f1", fs_writeblock("user2", "/f1", 0, bad));
    report("user2 deletes /f1", fs_delete("user2", "/f1"));
    read_and_print("user2", "/d1/sub/y", 0);
    report("user2 writes /d1/sub/y", fs_writeblock("user2", "/d1/sub/y", 0, bad));
    report("user2 deletes /d1/sub/y", fs_delete("user2", "/d1/sub/y"));
    report("user2 creates /d1/sub/z", fs_create("user2", "/d1/sub/z", 'f'));
    report("user2 deletes /d1/x", fs_delete("user2", "/d1/x"));

    // Only the owner can delete an empty directory
    report("user1 creates /e1", fs_create("user1", "/e1", 'd'));
    report("user2 deletes /e1", fs_delete("user2", "/e1"));
    report("user1 deletes /e1", fs_delete("user1", "/e1"));
    report("user1 deletes /d2", fs_delete("user1", "/d2"));
    report("user2 deletes /d2", fs_delete("user2", "/d2"));

    // Everything that belongs to its owner must still be intact
    read_and_print("user1", "/f1", 0);
    read_and_print("user1", "/d1/sub/y", 0);
    read_and_print("user2", "/f2", 0);
}