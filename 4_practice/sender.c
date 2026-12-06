#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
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
    int fd = open_shared(O_CREAT | O_RDWR);
    if (fd == -1) {
        perror("shm_open");
        return 1;
    }

    if (lock_byte(fd, 0, F_WRLCK, F_SETLK) == -1) {
        if (errno == EACCES || errno == EAGAIN)
            puts("Sender is already running.");
        else
            perror("sender lock");
        return 1;
    }

    if (ftruncate(fd, MESSAGE_SIZE) == -1) {
        perror("ftruncate");
        return 1;
    }
    char *message = mmap(NULL, MESSAGE_SIZE, PROT_WRITE, MAP_SHARED, fd, 0);
    if (message == MAP_FAILED) {
        perror("mmap");
        return 1;
    }

    for (;;) {
        if (lock_byte(fd, 1, F_WRLCK, F_SETLKW) == -1) {
            perror("message lock");
            return 1;
        }
        time_t now = time(NULL);
        snprintf(message, MESSAGE_SIZE, "Sender PID: %d, time: %s",
                 getpid(), ctime(&now));
        if (lock_byte(fd, 1, F_UNLCK, F_SETLK) == -1) {
            perror("message unlock");
            return 1;
        }
        sleep(1);
    }
}
