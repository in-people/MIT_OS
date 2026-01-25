#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

// Sieve process: receives a stream of integers from in_pipe[0],
// prints the first as a prime, then forwards numbers not divisible
// by that prime to a new child via out_pipe.
void sieve(int in_pipe[2])
{
    close(in_pipe[1]);  // Not writing to input pipe

    int prime;
    if (read(in_pipe[0], &prime, sizeof(prime)) != sizeof(prime)) {
        // No more numbers → terminate
        close(in_pipe[0]);
        exit(0);
    }

    printf("prime %d\n", prime);

    int out_pipe[2];
    pipe(out_pipe);

    if (fork() == 0) {
        // Child continues the sieve with new pipe
        sieve(out_pipe);
    } else {
        // Parent filters and forwards
        close(out_pipe[0]);  // Close unused read end

        int n;
        while (read(in_pipe[0], &n, sizeof(n)) == sizeof(n)) {
            if (n % prime != 0) {
                write(out_pipe[1], &n, sizeof(n));
            }
        }

        close(in_pipe[0]);
        close(out_pipe[1]);
        wait(0);  // Wait for child sieve to finish
    }

    exit(0);
}

int main(int argc, char *argv[])
{
    int p[2];
    pipe(p);

    if (fork() == 0) {
        // First sieve process
        sieve(p);
    } else {
        // Generator: send numbers 2..35 into the pipeline
        close(p[0]);  // Not reading from this end

        for (int i = 2; i <= 35; i++) {
            if (write(p[1], &i, sizeof(i)) != sizeof(i)) {
                fprintf(2, "failed to write %d to pipe\n", i);
                exit(1);
            }
        }

        close(p[1]);
        wait(0);  // Wait for entire sieve chain to finish
    }

    exit(0);
}