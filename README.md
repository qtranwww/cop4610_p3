# COP4610_Project3: FAT32 File System Utility

Group 34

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
|
├── src/
│   ├── create.c
│   ├── directory.c
│   ├── fat32.c
│   ├── fs_helpers.c
│   ├── lexer.c
│   ├── main.c
│   ├── mv.c
│   ├── open_file.c
│   ├── rm.c
│   ├── rmdir.c
│   └── write.c
|
├── include/
│   ├── create.h
│   ├── directory.h
│   ├── fat32.h
│   ├── fs_helpers.h
│   ├── lexer.h
│   ├── mv.h
│   ├── open_file.h
│   ├── rm.h
│   ├── rmdir.h
│   └── write.h
|
├── README.md
└── Makefile
```
## How to Compile & Execute

### Requirements
- **Compiler**: `gcc`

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

## Use of AI

AI was used to create a test for writing data across multiple FAT32 clusters.
The Python command generates a string of 600 `A` characters and sends commands
to the program automatically:

```bash
python3 -c 'print("creat LARGE\nopen LARGE -rw\nwrite LARGE \"" + "A"*600 + "\"\nlseek LARGE 0\nread LARGE 600\nexit")' | ./bin/filesys large.img
```

The 600-byte string was chosen to cross a cluster boundary in the test image.
This verifies that `write` can increase the file size, allocate and link another
cluster in the FAT, and continue writing without losing data. The following
`read` also verifies that data can be read correctly across the cluster chain.

The expected result is exactly 600 `A` characters with no error. `large.img` is
only a test copy of the FAT32 image, while `LARGE` is the file created inside it.
