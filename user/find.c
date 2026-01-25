#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"

void find_helper(char const *path, char const *target){
    char buf[512], *p;
    int fd; // file descriptor
    // struct dirent de; → One entry (name + inode) while scanning a directory.
    // struct stat st; → Full metadata about a specific file/directory (type, size, etc.).
    struct dirent de;
    struct stat st;

    if((fd = open(path, 0)) < 0){
        fprintf(2, "find: cannot open %s\n", path);
        exit(1);
    }

    if(fstat(fd, &st) < 0){
        fprintf(2, "find: cannot stat %s\n", path);
        exit(1);
    }

    switch(st.type){
        case T_FILE:
            fprintf(2, "Usage: find <path> <target>\n");
            exit(1);
        case T_DIR:
            // <parent_path>/<filename> → Full path of the directory entry
            if(strlen(path) + 1 + DIRSIZ + 1 > sizeof buf){
                fprintf(2, "find: path too long\n");
                exit(1);
            }

            strcpy(buf, path);
            p = buf + strlen(buf);
            *p++ = '/';

            // Traverse all valid entries in the current directory (skipping "." and ".."). For each entry:
            // If it is a directory, recursively descend into it;
            // If it is a regular file, check whether its name matches the target; if so, print its full path.
            while(read(fd, &de, sizeof(de)) == sizeof(de)){
                if(de.inum == 0 || strcmp(de.name, ".") == 0 || strcmp(de.name, "..") == 0)
                    continue;
                memmove(p, de.name, DIRSIZ);
                p[DIRSIZ] = 0;
                if(stat(buf, &st) < 0){
                    printf("find: cannot stat %s\n", buf);
                    continue;
                }

                if(st.type == T_DIR){
                    find_helper(buf, target);
                }else if(st.type == T_FILE){
                    if(strcmp(de.name, target) == 0){
                        printf("%s\n", buf);
                    }
                }
            }
            break;
    }

    close(fd);
}

int main(int argc, char const *argv[]){
    if (argc < 3){
        fprintf(2, "usage: find <path> <target>\n");
        exit(1);
    }

    char const *path = argv[1];
    char const *target = argv[2];
    find_helper(path, target);
    exit(0);
}