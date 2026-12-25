// Code for file server

#include <iostream>
#include <cstdlib>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <boost/thread.hpp>
#include <string>
#include <sstream>
#include <vector>
#include <cstring>

#include "fs_server.h"

static const size_t MAX_REQUEST_LEN = 256;
static const int LISTEN_BACKLOG = 30;       // pending connection queue length
static const unsigned int ROOT_INODE_BLOCK = 0;

struct request{

    std::string command;
    std::string user;
    std::string path;
    long block = 0;
    char type = 'f';
    char data[FS_BLOCKSIZE];

};

/*
 * recv_all
 *
 * Receives len bytes into buf.
 * Looping because recv may return less than requested.
 * Returns false on error, or if the client closes the
 * connection early.
 */
bool recv_all(int sock, char* buf, size_t len) {

    size_t got = 0;
    while (got < len) {
        ssize_t n = recv(sock, buf + got, len - got, 0);
        if (n <= 0) {
            return false;
        }
        got += n;
    }
    return true;
}

/*
 * recv_request_string
 *
 * Reads the request string (up to the terminating null) one byte
 * at a time into req, without the null. Returns false on error,
 * early close, or if the string exceeds MAX_REQUEST_LEN.
 */
bool recv_request_string(int sock, std::string& req) {

    req.clear();
    while (true) {
        char c;
        if (recv(sock, &c, 1, 0) <= 0) {
            return false;
        }
        if (c == '\0') {
            return true;
        }
        if (req.size() >= MAX_REQUEST_LEN) {
            return false;
        }
        req.push_back(c);
    }
}

/*
 * send_all
 * 
 * Sends exactly len bytes from buf, looping because send
 * may send less than requested. 
 * Uses MSG_NOSIGNAL so a client that has hung up doesn't 
 * kill the server. Returns false on error.
 */
bool send_all(int sock, const char* buf, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(sock, buf + sent, len - sent, MSG_NOSIGNAL);
        if (n <= 0){
            return false;
        }
        sent += n;
    }
    return true;
}

/*
 * parse_request
 *
 * Parses req_str into r. Rebuilds the request string from
 * the parsed fields and requires it to equal the input,
 * which rejects any bad request. Returns false if invalid.
 * Block numbers at or beyond FS_MAXFILEBLOCKS are rejected.
 */
bool parse_request(const std::string& req_str, request& r) {

    std::istringstream in (req_str);

    if(!(in >> r.command >> r.user >> r.path)) {
        return false;
    }
    std::string rebuilt = r.command + " " + r.user + " " + r.path;

    if (r.command == "FS_READBLOCK" || r.command == "FS_WRITEBLOCK") {
        if (!(in >> r.block ) || r.block < 0 || r.block >= FS_MAXFILEBLOCKS) {
            return false;
        }
        rebuilt += " " + std::to_string(r.block);
    }
    else if (r.command == "FS_CREATE") {
        std::string t;
        if (!(in >> t) || (t != "f" && t != "d")) {
            return false;

        }
        r.type = t[0];
        rebuilt += " " + t;
    }
    else if (r.command != "FS_DELETE"){
        return false;
    }

    if (rebuilt != req_str) {
        return false;
    }
    if (r.user.size() > FS_MAXUSERNAME || r.path.size() > FS_MAXPATHNAME) {
        return false;
    }
    return true;
}

// In memory free list: block_used[b] is true if disk block b is in use.
// Protected by free_list_lock
static bool block_used[FS_DISKSIZE];
static boost::mutex free_list_lock;

/*
 * mark_used
 * 
 * Marks the inode at inode_block and all of its data blocks as used.
 * If it is a directory, recurses into every used directory entry.
 * Only called during startup, before any threads are created.
 */
void mark_used(unsigned int inode_block) {
    block_used[inode_block] = true;

    fs_inode inode;
    disk_readblock(inode_block, &inode);
    for (unsigned int i = 0; i < inode.size; i++) {
        block_used[inode.blocks[i]] = true;
    }

    if (inode.type != 'd') {
        return;
    }
    for (unsigned int i = 0; i < inode.size; i++) {
        fs_direntry entries [FS_DIRENTRIES];
        disk_readblock(inode.blocks[i], entries);
        for (unsigned int j = 0; j < FS_DIRENTRIES; j++) {
            if (entries[j].inode_block != 0) {
                mark_used(entries[j].inode_block);
            }
        }
    }
}

/*
 * init_free_list
 *
 * Builds the free list by scanning the file system on the disk.
 */
void init_free_list(){
    mark_used(ROOT_INODE_BLOCK);   // the root inode is always block 0
}

/*
 * alloc_block
 *
 * Returns the lowest-numbered free disk block and marks it used
 * or -1 if the disk is full.
 */
int alloc_block() {
    boost::lock_guard<boost::mutex> lock(free_list_lock);
    for (unsigned int b = 0; b < FS_DISKSIZE; b ++) {
        if (!block_used[b]) {
            block_used[b] = true;
            return b;
        }
    }
    return -1;
}

/*
 * free_block
 *
 * Marks disk block b as free.
 */
void free_block(unsigned int b) {
    boost::lock_guard<boost::mutex> lock(free_list_lock);
    block_used[b] = false;
}

/*
 * split_path
 *
 * Validates path and splits it into its components.
 * e.g. "/a/b" gives {"a", "b"}
 * Returns false if the path is invalid. It must start with '/',
 * must not end with '/', must have no empty components, and
 * each component must be at most FS_MAXFILENAME characters long.
 * The root "/" by itself is also rejected, since no operaton
 * can target it.
 */
bool split_path(const std::string& path , std::vector<std::string>& parts) {
    parts.clear();
    if (path.size() < 2 || path[0] != '/' || path.back() == '/') {
        return false;
    }

    std::istringstream in(path.substr(1));
    std::string name;
    while (std::getline(in, name, '/')) {
        if (name.empty() || name.size() > FS_MAXFILENAME) {
            return false;
        }
        parts.push_back(name);
    }
    return true;
}

/*
 * find_entry
 *
 * Searches the directory described by dir, for an entry called name,
 * reading its blocks in order. Returns the entry's inode block, or
 * 0 if no such entry exists.
 */
unsigned int find_entry(const fs_inode& dir, const std::string& name) {
    for (unsigned int i = 0; i < dir.size; i++) {
        fs_direntry entries[FS_DIRENTRIES];
        disk_readblock(dir.blocks[i], entries);
        for (unsigned int j = 0; j < FS_DIRENTRIES; j++) {
            if (entries[j].inode_block != 0 && 
                strncmp(entries[j].name, name.c_str(), FS_MAXFILENAME + 1) == 0) {
                return entries[j].inode_block;
            }
        }
    }
    return 0;
}

// One reader/writer lock per file or directory, indexed by the block
// number of its inode. The lock covers the inode and all the data blocks.
static boost::shared_mutex inode_locks[FS_DISKSIZE];


/*
 * held_lock
 *
 * Holds either a shared or an exclusive lock on one inode; 
 */
struct held_lock {
    boost::shared_lock<boost::shared_mutex> shared;
    boost::unique_lock<boost::shared_mutex> exclusive;

    // Release whichever lock is held (safe to call when none is)
    void release() {
        if (shared.owns_lock()) {
            shared.unlock();
        }
        if (exclusive.owns_lock()) {
            exclusive.unlock();
        }
    }
};

/*
 * acquire
 *
 * Locks the lock for inode_block, exclusively or shared, and stores
 * it in lock. The lock is taken before lock's old contents (if any)
 * are touched.
 */
void acquire(held_lock& lock, unsigned int inode_block, bool exclusive) {

    if (exclusive) {
        lock.exclusive = boost::unique_lock<boost::shared_mutex>(inode_locks[inode_block]);
    }
    else {
        lock.shared = boost::shared_lock<boost::shared_mutex>(inode_locks[inode_block]);
    }
}

/*
 * lookup
 *
 * Goes through the first [count] components of [parts], starting at the root,
 * using hand-over-hand locking: each entry is locked before the one above
 * it is released. Every directory passed through, and the final entry, 
 * must exist and be owned by [user] (the root is owned by everyone). 
 * On success, sets [inode_block] and [inode] to the final entry, 
 * returns true, and leaves the final entry locked in [lock] 
 * (exclusively if [exclusive_last], else shared).
 * Use count = parts.size() to find the target itself, or
 * parts.size() - 1 to find its parent directory.
 */
bool lookup(const std::vector<std::string>& parts, size_t count,
            const std::string& user, bool exclusive_last, held_lock& lock, 
            unsigned int& inode_block, fs_inode& inode) {

    inode_block = ROOT_INODE_BLOCK;
    acquire(lock, ROOT_INODE_BLOCK, exclusive_last && count == 0);
    disk_readblock(ROOT_INODE_BLOCK, &inode);

    for (size_t i = 0; i < count; i++) {
        if (inode.type != 'd') {
            return false;
        }
        unsigned int child = find_entry(inode, parts[i]);
        if (child == 0) {
            return false;
        }

        // Lock the child before releasing the parent
        held_lock next;
        acquire(next, child, exclusive_last && i + 1 == count);
        lock = std::move(next);

        inode_block = child;
        disk_readblock(child, &inode);
        if (strncmp(inode.owner, user.c_str(), FS_MAXUSERNAME + 1) != 0) {
            return false;
        }
    }
    return true;
}

/*
 * handle_readblock
 *
 * Carries out an FS_READBLOCK request. On success, 
 * sends the request string, its null terminator, and then 
 * the block's data. On any error, returns without sending anything.
 * (The caller closes the socket.)
 */
void handle_readblock(int sock, const request& req, const std::string& req_str) {
    std::vector<std::string> parts;
    if (!split_path(req.path, parts)) {
        return;
    }

    unsigned int inode_block;
    fs_inode inode;
    held_lock lock;
    if (!lookup(parts, parts.size(), req.user, false, lock, inode_block, inode)){
        return;
    }
    if (inode.type != 'f' || req.block >= inode.size) {
        return;
    }

    char data [FS_BLOCKSIZE];
    disk_readblock(inode.blocks[req.block], data);
    lock.release();

    std::string response = req_str;
    response.push_back('\0');
    response.append(data, FS_BLOCKSIZE);
    send_all(sock, response.data(), response.size());
}

/*
 * fill_direntry
 *
 * Sets entry to the given name and inode block,
 * clearing any leftover bytes in the name field.
 */
void fill_direntry(fs_direntry& entry, const std::string& name, 
                   unsigned int inode_block) {
    
    memset(&entry, 0, sizeof(entry));
    memcpy(entry.name, name.c_str(), name.size());
    entry.inode_block = inode_block;
}

/*
 * handle_create
 *
 * Carries out an FS_CREATE request. The parent directory must exist and
 * be owned by the user, the name must not exist, and there must be room
 * on disk and in the directory. 
 * New entries go in the lowest-numbered unused directory entry.
 * If there is none, the directory grows by one block.
 * Disk writes are ordered so the file system is always consistent:
 * new inode, then the directory block pointing to it, then 
 * (if the directory grew) the parent inode.
 * On success, sends the request string and its null.
 * On any error, sends nothing.
 */
void handle_create(int sock, const request& req, const std::string& req_str) {

    std::vector<std::string> parts;
    if (!split_path(req.path, parts) || parts.empty()) {
        return;
    }

    unsigned int parent_block;
    fs_inode parent;
    held_lock lock;
    if (!lookup(parts, parts.size() - 1, req.user, true, lock, parent_block, parent)) {
        return;
    }
    if (parent.type != 'd') {
        return;
    }
    const std::string& name = parts.back();

    // One pass over the parent: reject duplicates and remember the first
    // unused direntry (and a copy of the block that holds it)
    fs_direntry entries[FS_DIRENTRIES];
    bool have_slot = false;
    unsigned int slot_back = 0;     //index into parent.blocks
    unsigned int slot = 0;          //index within that blocks
    for (unsigned int i = 0; i < parent.size; i++) {
        fs_direntry block_entries[FS_DIRENTRIES];
        disk_readblock (parent.blocks[i], block_entries);
        for (unsigned int j = 0; j < FS_DIRENTRIES; j++) {
            if (block_entries[j].inode_block != 0) {
                if (strncmp(block_entries[j].name, name.c_str(), 
                            FS_MAXFILENAME + 1) == 0) {
                    return;
                }
            }
            else if(!have_slot) {
                have_slot = true;
                slot_back = i;
                slot = j;
                memcpy(entries, block_entries, sizeof(entries));
            }
        }
    }

    // if every direntry is used, the directory must grow by a block
    bool grow = !have_slot;
    if (grow && parent.size >= FS_MAXFILEBLOCKS) {
        return;
    }

    int inode_blk = alloc_block();
    if (inode_blk < 0) {
        return;
    }
    int dir_blk = -1;
    if (grow) {
        dir_blk = alloc_block();
        if (dir_blk < 0) {
            free_block(inode_blk);
            return;
        }
    }

    // 1. New inode (nothing points to it yet)
    fs_inode new_inode{};
    new_inode.type = req.type;
    memcpy(new_inode.owner, req.user.c_str(), req.user.size());
    new_inode.size = 0;
    disk_writeblock(inode_blk, &new_inode);

    // 2. Directory block that points to the new inode
    if(grow) {
        fs_direntry fresh[FS_DIRENTRIES]{};
        fill_direntry(fresh[0], name, inode_blk);
        disk_writeblock(dir_blk, fresh);

        // 3. Parent inode, now pointing to the new directory block
        parent.blocks[parent.size] = dir_blk;
        parent.size++;
        disk_writeblock(parent_block, &parent);
    }
    else {
        fill_direntry(entries[slot], name, inode_blk);
        disk_writeblock(parent.blocks[slot_back], entries);
    }

    lock.release();
    send_all(sock, req_str.c_str(), req_str.size() + 1);
}

/*
 * handle_writeblock
 *
 * Carries out an FS_WRITEBLOCK request. The target must be a file
 * owned by the user, and the block index must be an existing block
 * (overwrite) or the block just past the end of the file (append).
 * An append needs a free disk block and room in the inode. The data
 * block is written before the inode that points to it. On success,
 * sends the request string and its null. On any error, sends nothing. 
 */
void handle_writeblock(int sock, const request& req, const std::string& req_str) {

    std::vector<std::string> parts;
    if (!split_path(req.path, parts)) {
        return;
    }

    unsigned int inode_block;
    fs_inode inode;
    held_lock lock;
    if (!lookup(parts, parts.size(), req.user, true, lock, inode_block, inode)) {
        return;
    }
    if (inode.type != 'f' || req.block > inode.size) {
        return;
    }

    if (req.block < inode.size) {
        // Overwrite an existing block; the inode does not change
        disk_writeblock(inode.blocks[req.block], req.data);
    }
    else {
        // Append one block to the end of the file
        if (inode.size >= FS_MAXFILEBLOCKS) {
            return;
        }
        int new_blk = alloc_block();
        if (new_blk < 0) {
            return;
        }
        disk_writeblock(new_blk, req.data);
        inode.blocks[inode.size] = new_blk;
        inode.size++;
        disk_writeblock(inode_block, &inode);
    }

    lock.release();
    send_all(sock, req_str.c_str(), req_str.size() + 1);
}

/*
 * handle_delete
 *
 * Carries out an FS_DELETE request. The target must exist and be owned
 * by the user, and a directory must be empty. The directory entry is 
 * marked unused. If that leaves its whole directory block unused, the 
 * block is removed from the parent inode (shifting the later entries up)
 * instead. Exactly one disk write is needed, and in-memory blocks
 * are freed only after it. On success, sends the request string and its
 * null. On any error, sends nothing.
 */
void handle_delete(int sock, const request& req, const std::string& req_str) {

    std::vector<std::string> parts;
    if (!split_path(req.path, parts) || parts.empty()) {
        return;
    }

    unsigned int parent_block;
    fs_inode parent;
    held_lock lock;
    if (!lookup(parts, parts.size() - 1, req.user, true, lock, parent_block, parent)) {
        return;
    }
    if (parent.type != 'd') {
        return;
    }
    const std::string& name = parts.back();

    // Find the entry, keeping a copy of the block that holds it
    fs_direntry entries[FS_DIRENTRIES];
    bool found = false;
    unsigned int dir_index = 0;         // index into parent.blocks
    unsigned int slot = 0;              // index within that block
    for (unsigned int i = 0; i < parent.size && !found; i++) {
        disk_readblock(parent.blocks[i], entries);
        for (unsigned int j = 0; j < FS_DIRENTRIES; j++) {
            if (entries[j].inode_block != 0 &&
                strncmp(entries[j].name, name.c_str(), FS_MAXFILENAME + 1) == 0){
                
                found = true;
                dir_index = i;
                slot = j;
                break;
            }
        }
    }
    if (!found) {
        return;
    }

    unsigned int target_block = entries[slot].inode_block;
    fs_inode target;
    boost::unique_lock<boost::shared_mutex> target_lock(inode_locks[target_block]);
    disk_readblock(target_block, &target);
    if (strncmp(target.owner, req.user.c_str(), FS_MAXUSERNAME + 1) != 0) {
        return;
    }
    if (target.type == 'd' && target.size != 0) {
        return;
    }

    // Mark the entry unused; see whether its whole block is now unused
    entries[slot].inode_block = 0;
    bool block_empty = true;
    for (unsigned int j = 0; j <FS_DIRENTRIES; j++) {
        if (entries[j].inode_block != 0) {
            block_empty = false;
        }
    }
    
    if (block_empty) {
        // Shrink the directory: drop this block from the parent inode
        unsigned int emptied_block = parent.blocks[dir_index];
        for (unsigned int k = dir_index; k + 1 < parent.size; k++) {
            parent.blocks[k] = parent.blocks[k + 1];
        }
        parent.size--;
        disk_writeblock(parent_block, &parent);
        free_block(emptied_block);
    }
    else {
        disk_writeblock(parent.blocks[dir_index], entries);
    }

    // The metadata no longer points to the target, so free its blocks
    for (unsigned int k = 0; k < target.size; k++) {
        free_block(target.blocks[k]);
    }
    free_block(target_block);

    target_lock.unlock();
    lock.release();
    send_all(sock, req_str.c_str(), req_str.size() + 1);
}

/*
 * handle_request
 * 
 * Runs in its own thread and services one client connection.
 * Takes the connected socket; closes it before returning.
 */
void handle_request(int sock) {

    std::string req_str;
    request req;

    if (!recv_request_string(sock, req_str) || !parse_request(req_str, req)) {
        close(sock);
        return;
    }
    if (req.command == "FS_WRITEBLOCK") {
        if (!recv_all(sock, req.data, FS_BLOCKSIZE)) {
            close(sock);
            return;
        }
    }

    if (req.command == "FS_READBLOCK") {
        handle_readblock(sock, req, req_str);
    }
    else if (req.command == "FS_CREATE") {
        handle_create(sock, req, req_str);
    }
    else if (req.command == "FS_WRITEBLOCK") {
        handle_writeblock(sock, req, req_str);
    }
    else if (req.command == "FS_DELETE") {
        handle_delete(sock, req, req_str);
    }

    close(sock);
}



/*
 * main
 *
 * Sets up the listening socket, prints the port, then accepts
 * connections forever, handing each one to a new thread.
 * Optional argument: the port number to listen on.
 */
int main(int argc, char** argv) {

    unsigned short port = 0;       // 0 means the OS picks a port.

    if (argc > 2) {
        std::cerr << "usage: " << argv[0] << " [port]" << std::endl;
        exit(1);
    }
    if (argc == 2) {
        port = atoi(argv[1]);
    }

    // Create the listening socket
    int listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock < 0) {
        perror("socket");
        exit(1);
    }

    // Allow the port to be reused right after the server is killed
    int yes = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    //Bind to the requested port on all interfaces
    sockaddr_in addr{};
    addr.sin_family =AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    if (bind(listen_sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        perror("bind");
        exit(1);
    }


    // Find out which port we actually got (matters when port was 0)
    socklen_t addr_len = sizeof(addr);
    if (getsockname(listen_sock, reinterpret_cast<sockaddr*>(&addr), &addr_len) < 0) {
        perror("getsockname");
        exit(1);
    }

    if (listen(listen_sock, LISTEN_BACKLOG) < 0) {
        perror("listen");
        exit(1);
    }

    init_free_list();

    print_port(ntohs(addr.sin_port));

    // Accept loop: one detached thread per connection.
    while(true) {
        int sock = accept(listen_sock, nullptr, nullptr);
        if (sock < 0){
            perror("accept");
            continue;
        }
        boost::thread t(handle_request, sock);
        t.detach();
    }
}
