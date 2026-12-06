#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MESSAGE_SIZE 128

static int open_shared(int flags) {
    char name[64];
    snprintf(name, sizeof name, "/mirea_shmem_%lu", (unsigned long)getuid());
    return shm_open(name, flags, 0600);
}

/* Byte 0 reserves the sender role. Byte 1 protects the message. */
static int lock_byte(int fd, off_t byte, short type, int command) {
    struct flock lock = {
        .l_type = type, .l_whence = SEEK_SET, .l_start = byte, .l_len = 1
    };
    return fcntl(fd, command, &lock);
}

int main(void) {
    int fd = open_shared(O_RDONLY);
    if (fd == -1) {
        perror("shm_open (start sender first)");
        return 1;
    }

    struct stat info;
    if (fstat(fd, &info) == -1) {
        perror("fstat");
        return 1;
    }
    if (info.st_size < MESSAGE_SIZE) {
        fputs("Shared memory is not ready. Start the sender first.\n", stderr);
        return 1;
    }

    const char *message = mmap(NULL, MESSAGE_SIZE, PROT_READ, MAP_SHARED, fd, 0);
    if (message == MAP_FAILED) {
        perror("mmap");
        return 1;
    }

    for (;;) {
        char copy[MESSAGE_SIZE];
        if (lock_byte(fd, 1, F_RDLCK, F_SETLKW) == -1) {
            perror("message lock");
            return 1;
        }
        memcpy(copy, message, sizeof copy);
        if (lock_byte(fd, 1, F_UNLCK, F_SETLK) == -1) {
            perror("message unlock");
            return 1;
        }

        if (copy[0] != '\0') {
            time_t now = time(NULL);
            printf("Receiver PID: %d, time: %sReceived: %s",
                   getpid(), ctime(&now), copy);
            fflush(stdout);
        }
        sleep(1);
    }
}
