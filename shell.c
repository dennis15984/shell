#include <ctype.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

void signal_SIGCHLD_handle(int sig) {
    while (waitpid(-1, NULL, WNOHANG) > 0)
        ;
}

int main()
{
    char buf[256];

    while (fgets(buf, sizeof(buf), stdin) != NULL) {
        if (fork() > 0) { // parent
            wait(NULL);
            continue;
        }
        //child
        // handle SIGCHLD
        struct sigaction act;
        act.sa_handler = signal_SIGCHLD_handle;
        sigemptyset(&act.sa_mask);
        act.sa_flags = SA_RESTART;
        sigaction(SIGCHLD, &act, NULL);

        if (buf[strlen(buf)] == '\n')
            buf[strlen(buf)] = '\0';

        for (char* next_cmd = strtok(buf, "|"); next_cmd != NULL; ) {
            char* current_cmd = next_cmd;
            next_cmd = strtok(NULL, "|");

            char* argv[10];
            int argv_index = 0;
            int new_argv = 1;
            for (;;) {
                if(*current_cmd == '\0') {
                    argv[argv_index] = NULL;
                    break;
                }
                if (isspace(*current_cmd)) {
                    *current_cmd++ = '\0';
                    new_argv = 1;
                    continue;
                }
                if (*current_cmd == '<') {
                    ++current_cmd;
                    while (isspace(*current_cmd))
                        ++current_cmd;
                    if (*current_cmd == '\0') {
                        printf("Please use cmd < file_name");
                        return -1;
                    }
                    char* filename = current_cmd;
                    while (!isspace(*current_cmd) && *current_cmd != '\0')
                        ++current_cmd;
                    if (*current_cmd != '\0')
                        *current_cmd++ = '\0';
                    int fd = open(filename, O_RDONLY);
                    if (fd < 0) {
                        perror("<");
                        return -1;
                    }
                    dup2(fd, 0);
                    close(fd);
                    continue;
                }
                if (*current_cmd == '>') {
                    int add = 0;
                    if (*++current_cmd == '>') {
                        add = 1;
                        ++current_cmd;
                    }
                    while (isspace(*current_cmd))
                        ++current_cmd;
                    if (*current_cmd == '\0') {
                        printf(add == 0 ? "Please use cmd > file_name" : "Please use cmd >> file_name");
                        return -1;
                    }
                    char* filename = current_cmd;
                    while (!isspace(*current_cmd) && *current_cmd != '\0')
                        ++current_cmd;
                    if (*current_cmd != '\0')
                        *current_cmd++ = '\0';
                    int fd = open(filename, add == 0 ? (O_WRONLY|O_CREAT) : (O_WRONLY|O_CREAT|O_APPEND), 0644);
                    if (fd < 0) {
                        perror(add == 0 ? ">" : ">>");
                        return -1;
                    }
                    dup2(fd, 1);
                    close(fd);
                    continue;
                }
                if (new_argv == 1) {
                    new_argv = 0;
                    argv[argv_index++] = current_cmd;
                }
                ++current_cmd;
            }
            if (argv_index == 0)
                continue;
            if (next_cmd != NULL) {
                int pipe_fd[2];
                pipe(pipe_fd);
                if (fork() == 0) {
                    close(pipe_fd[0]);
                    dup2(pipe_fd[1], STDOUT_FILENO);
                    close(pipe_fd[1]);
                    execvp(argv[0], argv);
                    return -1;
                }
                close(pipe_fd[1]);
                dup2(pipe_fd[0], STDIN_FILENO);
                close(pipe_fd[1]);
                continue;
            }
            execvp(argv[0], argv);
        }
    }
    return 0;
}
