
/*
 * test3.cpp
 *
 * Length boundaries: file name of FS_MAXFILENAME vs
 * one more, full path of FS_MAXPATHNAME vs one more,
 * user name of FS_MAXUSERNAME vs one more.
 */
#include <iostream>
#include <cstdlib>
#include <string>
#include "fs_client.h"

/*
 * report
 *
 * Prints a label and the return status of one file server call.
 */
static void report(const char* what, int status) {
    std::cout << what << ": " << status << std::endl;
}

// Tests names, paths and user names at the length limit
// and one past it, printing every status.
int main(int argc, char* argv[]){
    if (argc != 3) {
        std:: cout << "Error: usage: " << argv[0] << " <server> <serverPort>\n";
        exit(1);
    }
    fs_clientinit(argv[1], atoi(argv[2]));

    char data[FS_BLOCKSIZE] = "data at the boundary";
    char buf[FS_BLOCKSIZE];

    // File name length
    std::string name_max(FS_MAXFILENAME, 'a');
    std::string name_over(FS_MAXFILENAME + 1, 'b');
    report("create name at limit", 
            fs_create("user1", ("/" + name_max).c_str(), 'f'));
    report("create name over limit", 
            fs_create("user1", ("/" + name_over).c_str(), 'f'));
    
    // Full path length: two max-length directories, then a file
    // whose name makes the whole path exactly FS_MAXPATHNAME (or one more)
    
    std::string dir1 = "/" + std::string(FS_MAXFILENAME, 'c');
    std::string dir2 = dir1 + "/" + std::string(FS_MAXFILENAME, 'd');
    size_t room = FS_MAXPATHNAME - dir2.size() - 1;
    std::string path_max = dir2 + "/" + std::string(room, 'e');
    std::string path_over = dir2 + "/" + std::string(room + 1, 'f');

    report("create dir1", fs_create("user1", dir1.c_str(), 'd'));
    report("create dir2", fs_create("user1", dir2.c_str(), 'd'));
    report("create path at limit", fs_create("user1", path_max.c_str(), 'f'));
    report("create path over limit", fs_create("user1", path_over.c_str(), 'f'));
    report("write path at limit", 
            fs_writeblock("user1", path_max.c_str(), 0, data));
    report("read path at limit", 
            fs_readblock("user1", path_max.c_str(), 0, buf));
    report("read path over limit", 
            fs_readblock("user1", path_over.c_str(), 0, buf));

    // User name length. user_over has the same first
    // FS_MAXUSERNAME characters as user_max, so a 
    // server that truncates would let it in.
    std::string user_max(FS_MAXUSERNAME, 'u');
    std::string user_over(FS_MAXUSERNAME + 1, 'u');
    report("Create as max user",
            fs_create(user_max.c_str(), "/owned", 'f'));
    report("Create as over-long user", 
            fs_create(user_over.c_str(), "/other", 'f'));
    report("write as max user", 
            fs_writeblock(user_max.c_str(), "/owned", 0, data));
    report("read as max user", 
            fs_readblock(user_max.c_str(), "/owned", 0, buf));
    report("read as over-long user", 
            fs_readblock(user_over.c_str(), "/owned", 0, buf));
    report("delete as over-long user", fs_delete(user_over.c_str(), "/owned"));
}