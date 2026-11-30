# FAT32 File System Utility

[Description]

## Group Members
- **Quan Tran**: qt24b@fsu.edu
- **Ty Officer**: tro23@fsu.edu
- **Alexander Turner**: ajt22@fsu.edu
## Division of Labor

### Part 1: Mounting the Image
- **Assigned to**: Quan, Ty

### Part 2: Navigation
- **Assigned to**: Quan, Ty

### Part 3: Create
- **Assigned to**: Ty, Alex

### Part 4: Read
- **Assigned to**: Ty, Alex

### Part 5: Update
- **Assigned to**: Alex, Quan

### Part 6: Delete
- **Assigned to**: ALex, Quan

## File Listing
```
filesys/
│
├── src/
│ ├── create.c
│ ├── directory.c
│ ├── fat32.c
│ ├── lexer.c
│ ├── main.c
│ └── open_file.c
│
├── include/
│ ├── create.h
│ ├── directory.h
│ ├── fat32.h
│ ├── lexer.h
│ └── open_file.h
│
├── .gitignore
├── README.md
└── Makefile
```
## How to Compile & Execute

### Requirements
- **Compiler**: e.g., `gcc` for C/C++, `rustc` for Rust.
- **Dependencies**: List any libraries or frameworks necessary (rust only).

### Compilation
```bash
make
./bin/filesys [path-to-file]
```
Example:
```bash
make
./bin/filesys /home/majors/qtran/COP4610/Project3/FAT32_file_system_image/fat32.img
```
or shorter:
```bash
make
./bin/filesys ~/COP4610/Project3/FAT32_file_system_image/fat32.img
```

## Bugs
- **Bug 1**: This is bug 1.
- **Bug 2**: This is bug 2.
- **Bug 3**: This is bug 3.

## Extra Credit
- **Extra Credit 1**: [Extra Credit Option]
- **Extra Credit 2**: [Extra Credit Option]
- **Extra Credit 3**: [Extra Credit Option]

## Considerations
[Description]
