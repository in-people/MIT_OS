#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

// Child process: reads a byte from the read end of the pipe (ping),
// then writes a byte back to the write end (pong).
void child_process(int read_fd, int write_fd)
{
    int pid = getpid();
    char buf[1];  // Only need 1 byte

    // Read "ping" from parent
    if (read(read_fd, buf, 1) != 1) {
        fprintf(2, "child: failed to read ping\n");
        exit(1);
    }
    close(read_fd);  // Close read end after reading

    printf("%d: received ping\n", pid);

    // Send "pong" back to parent
    if (write(write_fd, buf, 1) != 1) {
        fprintf(2, "child: failed to write pong\n");
        exit(1);
    }
    close(write_fd);  // Close write end after writing
    exit(0);
}

// Parent process: writes a byte to the write end of the pipe (ping),
// waits for the child to finish, then reads a byte from the read end (pong).
void parent_process(int read_fd, int write_fd)
{
    int pid = getpid();
    char buf[1];  // Only need 1 byte

    // Send "ping" to child
    if (write(write_fd, buf, 1) != 1) {
        fprintf(2, "parent: failed to write ping\n");
        exit(1);
    }
    close(write_fd);  // Close write end after writing

    // Wait for child to complete its work
    wait(0);

    // Read "pong" from child
    if (read(read_fd, buf, 1) != 1) {
        fprintf(2, "parent: failed to read pong\n");
        exit(1);
    }
    fprintf(2, "%d: received pong\n", pid);
    close(read_fd);  // Close read end after reading
    exit(0);
}

int
main(int argc, char *argv[])
{
    int p[2];
    if (pipe(p) < 0) {
        fprintf(2, "failed to create pipe\n");
        exit(1);
    }

    int pid = fork();
    if (pid == 0) {
        child_process(p[0], p[1]);  // Child process
    } else if (pid > 0) {
        parent_process(p[0], p[1]);  // Parent process
    } else {
        fprintf(2, "fork failed\n");  // Fork failed
        exit(1);
    }

    // Should not reach here
    return 0;
}