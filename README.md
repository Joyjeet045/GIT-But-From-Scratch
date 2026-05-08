# MyGit

A clean-room implementation of Git written in C++17. Implements 33 commands covering repository management, staging, committing, branching, merging, diffing, networking, and debugging.

## Build

Requires CMake 3.14+ and a C++17 compiler (GCC, Clang, or MSVC). Zlib is fetched automatically at build time.

```
mkdir build
cd build
cmake ..
cmake --build .
```

The binary is located at `build/mygit.exe` (Windows) or `build/mygit` (Linux/Mac).

## Project Structure

```
src/
├── cmd/main.cpp              CLI entry point
├── core/
│   ├── objects/              Blob, Tree, Commit (DAG primitives)
│   ├── refs/                 HEAD, branch/tag pointers, reflog
│   ├── index/                Staging area (DIRC v2 binary format)
│   ├── config/               Repository init, .gitignore, .git/config
│   └── ops/                  Checkout, merge, GC, clone
├── storage/                  Zlib compression, packfile parsing
└── util/                     SHA-1 hashing, Myers diff algorithm
```

## Commands

### Repository Setup

```
mygit init
```
Creates a new repository with `.git/` directory structure.

```
mygit config <key> <value>
```
Sets a config value in `.git/config`. Supported keys: `user.name`, `user.email`.

```
mygit remote add <name> <url>
```
Saves a remote URL to `.git/config`.

### Staging Files

```
mygit add <file>
```
Hashes the file, writes a blob to the object database, and adds an entry to the index.

```
mygit rm [--cached] <file>
```
Removes a file from the index. Without `--cached`, also deletes it from disk.

```
mygit mv <old_path> <new_path>
```
Renames a file on disk and updates the index.

```
mygit ls-files
```
Lists all files currently tracked in the index.

### Committing

```
mygit commit -m "<message>"
```
Creates a commit from the current index. Runs `write-tree` internally, then writes a commit object and updates the branch ref.

```
mygit commit --amend -m "<message>"
```
Replaces the most recent commit. Reuses its parent pointers but creates a new commit object with the updated tree and/or message.

### Viewing History

```
mygit log
```
Prints the commit history starting from HEAD, following parent pointers.

```
mygit show [<commit>]
```
Displays a commit's metadata and the diff against its parent. Defaults to HEAD.

```
mygit reflog
```
Shows a chronological log of all HEAD movements (commits, checkouts, merges, rebases).

### Branching and Tags

```
mygit branch <name>
```
Creates a new branch pointing to the current HEAD commit.

```
mygit tag <name>
```
Creates a tag pointing to the current HEAD commit.

```
mygit checkout <branch_or_commit>
```
Switches HEAD to the target branch or commit and updates the working directory.

```
mygit checkout -b <name>
```
Creates a new branch and checks it out in one step.

### Merging and Rebasing

```
mygit merge <branch>
```
Merges the target branch into the current branch. Supports fast-forward and 3-way merge with conflict markers (`<<<<<<< HEAD`).

```
mygit rebase <branch>
```
Replays the current branch's commits on top of the target branch.

```
mygit cherry-pick <commit_hash>
```
Applies the changes from a single commit onto the current branch as a new commit.

```
mygit revert <commit_hash>
```
Creates a new commit that undoes the changes introduced by the specified commit.

### Resetting

```
mygit reset <target>
```
Moves the current branch pointer to the target. Does not change the working directory.

```
mygit reset --hard <target>
```
Moves the branch pointer and forces the working directory to match the target commit.

### Diffing and Debugging

```
mygit status
```
Shows staged files, modified (unstaged) files, and untracked files.

```
mygit diff <hash1> <hash2>
```
Computes a line-by-line diff between two blob objects using the Myers algorithm.

```
mygit blame <file>
```
Annotates each line of a file with the commit hash that last modified it.

```
mygit bisect start
mygit bisect bad [<commit>]
mygit bisect good <commit>
mygit bisect reset
```
Binary search through commit history. Mark a commit as bad and one as good; the engine checks out the midpoint for you to test.

### Stashing

```
mygit stash
```
Saves uncommitted changes as a temporary commit in `refs/stash` and resets the working directory.

```
mygit stash pop
```
Restores the stashed changes and removes the stash entry.

### Low-Level Plumbing

```
mygit hash-object [-w] <file>
```
Computes the SHA-1 hash of a file. With `-w`, writes the compressed blob to the object database.

```
mygit cat-file -p <hash>
```
Decompresses and prints the contents of any object (blob, tree, or commit).

```
mygit write-tree
```
Recursively hashes the working directory into a tree object and returns its hash.

```
mygit commit-tree <tree_hash> [-p <parent>] -m "<message>"
```
Creates a commit object from a tree hash and optional parent(s).

### Maintenance

```
mygit gc
```
Runs garbage collection. Traverses all reachable objects from refs and deletes unreachable (dangling) loose objects.

### Networking

```
mygit clone <url> <directory>
```
Clones a remote repository over HTTP. Performs ref discovery, packfile download, delta decompression, and checkout.

```
mygit fetch <url>
```
Downloads new objects from a remote without modifying the working directory or local branches. Updates `refs/remotes/origin/`.

## .gitignore

Create a `.gitignore` file in the repository root. One pattern per line. Files matching these patterns are excluded from `write-tree` and `status`.

```
build/
*.o
*.exe
```

## Dependencies

- **Zlib** — fetched automatically via CMake `FetchContent`
- **curl** — used by `clone` and `fetch` for HTTP transport (ships with Windows 10+ and most Linux distributions)
