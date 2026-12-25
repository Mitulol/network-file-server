# Multithreaded Network File Server (C++20, Boost.Thread, TCP sockets)

A concurrent file server for a hierarchical file system with per-user ownership.

## What it does
- Create, read, write and delete over TCP, one thread per connection
- Reader-writer lock per inode with hand-over-hand path traversal
- Disk writes ordered for crash consistency
- Strict validation of client requests

## Build and test
```sh
cmake -B build && cmake --build build
./createfs
./build/fs 8000
```

## Layout
`fs.cpp` is the implementation and `tests/` holds 9 client test programs. The `fs_*.h` headers, `libfs_*.o` libraries and `createfs`/`showfs` tools are provided support files that I did not write.

## Author
Mitul Goel | [GitHub](https://github.com/Mitulol) | [LinkedIn](https://www.linkedin.com/in/mitul-goel)  
B.S.E. Computer Science, University of Michigan

Private repository: please do not redistribute.
