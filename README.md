# MyGit - A Simple Version Control System in C++

MyGit is a simplified version control system implemented in C++. It mimics some basic functionalities of Git, such as initializing a repository, adding files, committing changes, and checking out specific commits. This project demonstrates how version control systems store and manage file versions.

## Features

- **init**: Initializes a new repository.
- **hash-object**: Creates a blob object for a file.
- **cat-file**: Shows the content or metadata of a specific object.
- **write-tree**: Saves a directory structure as a tree object.
- **ls-tree**: Lists the contents of a tree object.
- **add**: Adds files or directories to the staging area.
- **commit**: Records changes to the repository.
- **log**: Shows commit history.
- **checkout**: Restores files to a specific commit.

## Installation

To use this project, you need to have the following installed:

- C++ compiler supporting C++20 (e.g., `g++`)
- OpenSSL library for SHA-1 hashing
- zlib library for compression

### Compiling the Project

Clone the repository and navigate to its directory, then compile with the following command:

```bash
g++ -std=c++20 mygit.cpp -o mygit -lssl -lcrypto -lz
```