/*
 * test2.cpp
 *
 * Invalid path syntax: no leading slash, trailing slash,
 * empty components, root, empty path, and a space inside
 * a name. Every bad path must be rejected and the valid
 * file must be left untouched. 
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

// Sends each kind of invalid path to create, read, write,
// and delete, printing every status, then checks that the 
// valid file is still intact.
int main(int argc, char* argv[]) {
    if (argc != 3) {
        std:: cout << "Error: usage: " << argv[0] << " <server> <serverPort>\n";
        exit(1);
    }
    fs_clientinit(argv[1], atoi(argv[2]));

    char good [FS_BLOCKSIZE] = "survivor data";
    char bad[FS_BLOCKSIZE] = "should never be written";

    report("create /d", fs_create("user1", "/d", 'd'));
    report ("create /d/f", fs_create("user1", "/d/f", 'f'));
    report ("write /d/f 0", fs_writeblock("user1", "/d/f", 0, good));

    report("create no leading slash", fs_create("user1", "x", 'f'));
    report("create trailing slash", fs_create("user1", "/x/", 'd'));
    report("create double slash at start", fs_create("user1", "//x", 'f'));
    report("create double slash in middle", fs_create("user1", "/d//x", 'f'));
    report("create root", fs_create("user1", "/", 'd'));
    report("create empty path", fs_create("user1", "", 'f'));
    report("create name with space", fs_create("user1", "/a b", 'f'));

    read_and_print("d/f", 0);
    read_and_print("/d/f/", 0);
    read_and_print("/d//f", 0);
    report("write trailing slash", fs_writeblock("user1", "/d/f/", 0, bad));
    report("write no leading slash", fs_writeblock("user1", "d/f", 0, bad));
    report("delete trailing slash", fs_delete("user1", "/d/f/"));
    report("delete double slash", fs_delete("user1", "/d//f"));
    report("delete root", fs_delete("user1", "/"));
    report("delete empty path", fs_delete("user1", ""));

    read_and_print("/d/f", 0);
    report("delete /d/f", fs_delete("user1", "/d/f"));
    report("delete /d", fs_delete("user1", "/d"));
}
