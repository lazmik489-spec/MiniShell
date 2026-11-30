#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <errno.h>

#define MAX_LINE 1024
#define MAX_ARGS 64

int parse_command(char *input, char *args[]);
int handle_builtin(char *args[]);
void execute_command(char *args[], int background);
void execute_redirect(char *args[]);
void execute_pipe(char *args[]);
void reap_background(void);
int is_builtin(char *cmd) {
    return strcmp(cmd, "cd") == 0 ||
           strcmp(cmd, "help") == 0 ||
           strcmp(cmd, "exit") == 0;
}

void wait_child(pid_t pid) {
    while (waitpid(pid, NULL, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            break;
        }
    }
}

void close_fd(int fd) {
    if (close(fd) == -1)
        perror("close");
}
int main(void) {
    char input[MAX_LINE];
    char *args[MAX_ARGS];

    while (1) {
        reap_background();
        printf("minishell> ");
        fflush(stdout);

        if (fgets(input, sizeof(input), stdin) == NULL)
            break;

        if (strchr(input, '\n') == NULL) {
    int ch = getchar();

    if (ch != '\n' && ch != EOF) {
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }

        fprintf(stderr, "minishell: input too long\n");
        continue;
    }
}

input[strcspn(input, "\n")] = '\0';

        int argc = parse_command(input, args);

        if (argc <= 0)
            continue;

        int background = 0;
        int has_pipe = 0;
        int has_redirect = 0;
        int invalid = 0;

        if (strcmp(args[argc - 1], "&") == 0) {
            background = 1;
            args[--argc] = NULL;
        }

        if (argc == 0) {
            fprintf(stderr, "minishell: missing command\n");
            continue;
        }

        for (int i = 0; i < argc; i++) {
            if (strcmp(args[i], "&") == 0)
                invalid = 1;

            if (strcmp(args[i], "|") == 0)
                has_pipe++;

            if (strcmp(args[i], ">") == 0 ||
                strcmp(args[i], "<") == 0 ||
                strcmp(args[i], ">>") == 0)
                has_redirect++;
        }

        if (invalid) {
            fprintf(stderr, "minishell: invalid use of &\n");
            continue;
        }

        if (has_pipe > 1 || has_redirect > 1 ||
            (has_pipe && has_redirect) ||
            (background && (has_pipe || has_redirect))) {
            fprintf(stderr, "minishell: unsupported combination\n");
            continue;
        }

        if (strcmp(args[0], "cd") == 0 ||
            strcmp(args[0], "help") == 0 ||
            strcmp(args[0], "exit") == 0) {

            if (background || has_pipe || has_redirect) {
                fprintf(stderr,
                        "minishell: unsupported built-in operation\n");
                continue;
            }
        }

        if (handle_builtin(args))
            continue;

        if (has_pipe)
            execute_pipe(args);
        else if (has_redirect)
            execute_redirect(args);
        else
            execute_command(args, background);
    }

    return 0;
}

int parse_command(char *input, char *args[]) {
    int count = 0;
    char *token = strtok(input, " \t");

    while (token != NULL) {
        if (count >= MAX_ARGS - 1) {
            fprintf(stderr, "minishell: too many arguments\n");
            args[count] = NULL;
            return -1;
        }

        args[count++] = token;
        token = strtok(NULL, " \t");
    }

    args[count] = NULL;
    return count;
}

int handle_builtin(char *args[]) {
    if (strcmp(args[0], "exit") == 0) {
        exit(0);
    }

    if (strcmp(args[0], "cd") == 0) {
        char *dir = args[1];

        if (dir == NULL) {
            dir = getenv("HOME");
        }

        if (dir == NULL) {
            fprintf(stderr, "HOME is not set\n");
            return 1;
        }

        if (chdir(dir) == -1) {
            perror("cd");
        }

        return 1;
    }

    if (strcmp(args[0], "help") == 0) {
        printf("MiniShell supported commands:\n");
        printf("cd [dir] - Change directory\n");
        printf("help - Display help\n");
        printf("exit - Exit MiniShell\n");
        printf("Supported operators: & > >> < |\n");

        return 1;
    }

    return 0;
}

void execute_command(char *args[], int background) {
    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return;
    }

    if (pid == 0) {
        execvp(args[0], args);

        fprintf(stderr, "minishell: %s: %s\n",
                args[0], strerror(errno));

        _exit(127);
    }

    if (background) {
        printf("[%d]\n", (int)pid);
        return;
    }

    while (waitpid(pid, NULL, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            break;
        }
    }
}

void execute_redirect(char *args[]) {
    int index = -1;

    for (int i = 0; args[i] != NULL; i++) {
        if (strcmp(args[i], ">") == 0 ||
            strcmp(args[i], ">>") == 0 ||
            strcmp(args[i], "<") == 0) {
            index = i;
            break;
        }
    }

    if (index <= 0 || args[index + 1] == NULL) {
        fprintf(stderr,
                "minishell: missing command or filename\n");
        return;
    }

    if (args[index + 2] != NULL) {
        fprintf(stderr,
                "minishell: invalid redirection syntax\n");
        return;
    }

    char *op = args[index];
    char *filename = args[index + 1];

    args[index] = NULL;

    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return;
    }

    if (pid == 0) {
        int fd;
        int target;

        if (strcmp(op, ">") == 0) {
            fd = open(filename,
                      O_WRONLY | O_CREAT | O_TRUNC, 0644);
            target = STDOUT_FILENO;
        } else if (strcmp(op, ">>") == 0) {
            fd = open(filename,
                      O_WRONLY | O_CREAT | O_APPEND, 0644);
            target = STDOUT_FILENO;
        } else {
            fd = open(filename, O_RDONLY);
            target = STDIN_FILENO;
        }

        if (fd == -1) {
            perror(filename);
            _exit(1);
        }

        if (fd != target) {
            if (dup2(fd, target) == -1) {
                perror("dup2");

                if (close(fd) == -1)
                    perror("close");

                _exit(1);
            }

            if (close(fd) == -1) {
                perror("close");
                _exit(1);
            }
        }

        execvp(args[0], args);

        fprintf(stderr, "minishell: %s: %s\n",
                args[0], strerror(errno));

        _exit(127);
    }

    while (waitpid(pid, NULL, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            break;
        }
    }
}

void execute_pipe(char *args[]) {
    int index = -1;

    for (int i = 0; args[i] != NULL; i++) {
        if (strcmp(args[i], "|") == 0) {
            index = i;
            break;
        }
    }

    if (index <= 0 || args[index + 1] == NULL) {
        fprintf(stderr,
                "minishell: missing command before or after |\n");
        return;
    }

    args[index] = NULL;

    char **left = args;
    char **right = &args[index + 1];

    if (is_builtin(left[0]) || is_builtin(right[0])) {
        fprintf(stderr,
                "minishell: built-ins are not supported in pipes\n");
        return;
    }

    int pipefd[2];

    if (pipe(pipefd) == -1) {
        perror("pipe");
        return;
    }

    pid_t pid1 = fork();

    if (pid1 < 0) {
        perror("fork");
        close_fd(pipefd[0]);
        close_fd(pipefd[1]);
        return;
    }

    if (pid1 == 0) {
        close_fd(pipefd[0]);

        if (dup2(pipefd[1], STDOUT_FILENO) == -1) {
            perror("dup2");
            close_fd(pipefd[1]);
            _exit(1);
        }

        if (pipefd[1] != STDOUT_FILENO)
            close_fd(pipefd[1]);

        execvp(left[0], left);

        fprintf(stderr, "minishell: %s: %s\n",
                left[0], strerror(errno));

        _exit(127);
    }

    pid_t pid2 = fork();

    if (pid2 < 0) {
        perror("fork");
        close_fd(pipefd[0]);
        close_fd(pipefd[1]);
        wait_child(pid1);
        return;
    }

    if (pid2 == 0) {
        close_fd(pipefd[1]);

        if (dup2(pipefd[0], STDIN_FILENO) == -1) {
            perror("dup2");
            close_fd(pipefd[0]);
            _exit(1);
        }

        if (pipefd[0] != STDIN_FILENO)
            close_fd(pipefd[0]);

        execvp(right[0], right);

        fprintf(stderr, "minishell: %s: %s\n",
                right[0], strerror(errno));

        _exit(127);
    }

    close_fd(pipefd[0]);
    close_fd(pipefd[1]);

    wait_child(pid1);
    wait_child(pid2);
}

void reap_background(void) {
    pid_t pid;

    while (1) {
        pid = waitpid(-1, NULL, WNOHANG);

        if (pid > 0) {
            printf("[%d] done\n", (int)pid);
        } else if (pid == 0) {
            break;
        } else {
            if (errno == EINTR)
                continue;

            if (errno != ECHILD)
                perror("waitpid");

            break;
        }
    }
}