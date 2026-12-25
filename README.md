# Multithreaded Network File Server (C++20, Boost.Thread, TCP sockets)

A concurrent, crash-consistent file server with a hierarchical file system and per-user ownership.

## Protocol
One request per TCP connection, a null-terminated string. An invalid or unauthorized request gets no reply, only a closed connection.

| Request | Effect |
|---|---|
| `FS_READBLOCK user path block` | Returns one block of a file |
| `FS_WRITEBLOCK user path block` + data | Overwrites a block, or appends the next one |
| `FS_CREATE user path f` or `d` | Creates a file or directory |
| `FS_DELETE user path` | Deletes a file or empty directory |

## Design
**Concurrency.** Each connection gets its own thread. Every inode has a reader-writer lock covering the inode and its data blocks. Path lookup is hand over hand:

```
  /a/b/c :   lock /  ->  lock a, unlock /  ->  lock b, unlock a  ->  lock c, unlock b
```
Locks are only ever taken from parent to child, so there is no deadlock, and operations in unrelated subtrees run in parallel. Reads take shared locks. A writer takes an exclusive lock only on the last inode of its lookup. Locks are released before the reply is sent, so a slow client does not block others.

**Crash consistency.** Disk metadata must never point to something invalid, so writes go from the leaves up:

| Operation | Write order |
|---|---|
| Create | new inode, then directory block, then parent inode (only if the directory grew) |
| Append | data block, then file inode |
| Delete | one write that unlinks the entry, then blocks are freed in memory |

The free block list lives only in memory and is rebuilt at startup by walking the tree, so it cannot disagree with the disk after a crash.

**Untrusted input.** Requests are length-limited, parsed, rebuilt from the parsed fields and compared with the original, which rejects extra spaces, leading zeros and trailing text. `send` uses `MSG_NOSIGNAL`, so a client that hangs up cannot kill the server.

**Limits:** threads are not pooled or capped, there is no defense against clients that stall a connection, and the protocol has no authentication or encryption.

## Build and run
Needs Boost.Thread.
```sh
cmake -B build && cmake --build build
chmod +x createfs showfs && ./createfs     # make an empty disk image
./build/fs 8000
```
In another terminal:
```sh
g++ -std=c++20 -I. tests/test1.cpp libfs_client.o -lboost_thread -o test1
./test1 localhost 8000
./showfs
```

## Tests
8 client programs in `tests/`: create, write, read and delete lifecycle; malformed paths; name and length limits; similar names; ownership between users; file size limits and directory growth and shrink; wrong-type and missing targets; deep paths and block reuse.

## Layout
`fs.cpp` is the implementation. The `fs_*.h` headers, `libfs_*.o` libraries and `createfs`/`showfs` tools are provided course files that I did not write.

## Author
Mitul Goel | [GitHub](https://github.com/Mitulol) | [LinkedIn](https://www.linkedin.com/in/mitul-goel)  
B.S.E. Computer Science, University of Michigan

Private repository: please do not redistribute.
