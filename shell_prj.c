#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>

#define MAX_NUM_ARGS 32
#define DELIMS " \t\r\n"
#define MAX_NUM_PIPES 16

//takes all the words of a line and puts them into a array and returns the number of words
int parse_line(char *line, char **args) {
    int count = 0;
    char *token = strtok(line, DELIMS);
    while (token != NULL && count < MAX_NUM_ARGS - 1) {
        args[count++] = token;
        token = strtok(NULL, DELIMS);
    }
    args[count] = NULL;
    return count;
}

int find_redirection(char **args, char **input_file, char **output_file){
    *input_file = NULL;
    *output_file = NULL;
    int x = 0;
    int y = 0;

    while (args[x] != NULL) {
        //if current arg is < and it has a file after it save the file, if it does not have a file or there was already a <, error 
        if (strcmp(args[x], "<") == 0) {
            if (args[x + 1] == NULL || *args[x + 1] == '<' || *args[x + 1] == '>') {
                fprintf(stderr, "shell_prj: syntax error near unexpected token '<'\n");
                return -1;
            }
            if (*input_file != NULL) {
                fprintf(stderr, "shell_prj: multiple input redirections not supported\n");
                return -1;
            }
            *input_file = args[x + 1];
            x += 2;
        //if current arg is > and it has a file after it save the file, if it does not have a file or there was already a >, error
        } else if (strcmp(args[x], ">") == 0) {
            if (args[x + 1] == NULL || *args[x + 1] == '<' || *args[x + 1] == '>') {
                fprintf(stderr, "shell_prj: syntax error near unexpected token '>'\n");
                return -1;
            }
            if (*output_file != NULL) {
                fprintf(stderr, "shell_prj: multiple output redirections not supported\n");
                return -1;
            }
            *output_file = args[x + 1];
            x += 2;
        } else {
            //shift over args
            args[y++] = args[x++];
        }
    }
    args[y] = NULL;
    return 0;
}

int find_pipe(char **args, char ***pipe_arr){
    int num_pipes = 0;
    int x = 0;

    //add first arg to pipe array, but if it is a | then error
    if (strcmp(args[0], "|") != 0) {
        pipe_arr[0] = &args[0];
        x++;
        num_pipes++;
    } else {
        fprintf(stderr, "shell_prj: syntax error near unexpected token '|'\n");
        return -1;
    }

    //keep finding pipes, but if there are two in a row or nothing comes after one error
    while (args[x] != NULL) {
        if (strcmp(args[x], "|") == 0) {
            if (args[x + 1] == NULL || *args[x + 1] == '|'){
                fprintf(stderr, "shell_prj: syntax error near unexpected token '|'\n");
                return -1;
            }
            args[x] = NULL;
            if (num_pipes >= MAX_NUM_PIPES){
                fprintf(stderr, "shell_prj: too many pipes\n");
                return -1;
            }
            pipe_arr[num_pipes++] = &args[x + 1];
            x++;
        } else {
           x++;
        }
    }
    return num_pipes;
}

int main(void) {
    char *line = NULL;
    size_t len = 0;
    char *args[MAX_NUM_ARGS];

    while (1) {
        printf("shell_prj>> ");
        fflush(stdout);

        //takes one line from standard input and stores it in line
        if (getline(&line, &len, stdin) == -1) {
            printf("\n");
            break;
        }

        int argc = parse_line(line, args);
        if (argc == 0) continue;

        //if the first argument is stop end shell_prj
        if (strcmp(args[0], "stop") == 0) {
            break;
        }

        // makes cd change directory to HOME if it's on its own, to args[1] if followed by one path, and errors otherwise
        if (strcmp(args[0], "cd") == 0) {
            if (argc > 2) {
                fprintf(stderr, "cd: too many arguments\n");
            } else {
                const char *path = (argc == 2) ? args[1] : getenv("HOME");
                if (path && chdir(path) != 0) {
                    perror("cd");
                }
            }
            continue;
        }

        //find pipes
        char **pipe_arr[MAX_NUM_PIPES];
        int num_pipes = find_pipe(args, pipe_arr);
        if ( num_pipes == -1){
            continue;
        }

        char *input_file[MAX_NUM_PIPES];
        char *output_file[MAX_NUM_PIPES];

        //find redirections
        int err = 0;
        for(int x = 0; x < num_pipes; x++){
            if(find_redirection(pipe_arr[x], &input_file[x], &output_file[x]) == -1) {
                err = 1;
                break;
            }
            //incase it only has a redirection
            if (pipe_arr[x][0] == NULL){
                fprintf(stderr, "shell_prj: syntax error near unexpected token\n");
                err = 1;
                break;
            }
        }

        if (err == 1) {
            continue;
        }

        int pipe_to_next[2];
        int pipe_from_prev = -1;

        for(int x = 0; x < num_pipes; x++){

            //if another pipe is needed make it
            if (x < num_pipes - 1) {
                if (pipe(pipe_to_next) == -1) {
                    perror("pipe");
                    if (pipe_from_prev != -1) close(pipe_from_prev);
                    break;
                }
            }

            //make a clone/child
            pid_t pid = fork();

            if (pid < 0) {
                //if fork failed close pipes and error
                if (pipe_from_prev != -1) close(pipe_from_prev);
                if (x < num_pipes - 1) {
                    close(pipe_to_next[0]);
                    close(pipe_to_next[1]);
                }
                perror("fork");
                break;
            } else if (pid == 0) {
                //clone/child takes this branch
                //connect stdin to previous pipe
                if (pipe_from_prev != -1) {
                    dup2(pipe_from_prev, STDIN_FILENO);
                    close(pipe_from_prev);
                }

                //connect stdout to current pipe
                if (x < num_pipes - 1) {
                    dup2(pipe_to_next[1], STDOUT_FILENO);
                    close(pipe_to_next[0]);
                    close(pipe_to_next[1]);
                }

                //redirects stdin of clone/child
                if (input_file[x] != NULL) {
                    //open new file descriptor
                    int file_descriptor_in = open(input_file[x], O_RDONLY);
                    if (file_descriptor_in == -1) {
                        perror(input_file[x]);
                        free(line);
                        exit(EXIT_FAILURE);
                    }
                    //set stdin to the new file descriptor
                    dup2(file_descriptor_in, STDIN_FILENO);
                    close(file_descriptor_in);
                }
                //redirects stdout of clone/child
                if (output_file[x] != NULL) {
                    int file_descriptor_out = open(output_file[x], O_WRONLY | O_CREAT | O_TRUNC, 0644);
                    if (file_descriptor_out == -1) {
                        perror(output_file[x]);
                        free(line);
                        exit(EXIT_FAILURE);
                    }
                    //set stdout to the new file descriptor
                    dup2(file_descriptor_out, STDOUT_FILENO);
                    close(file_descriptor_out);
                }

                //clone/child is replaced with the program execvp finds otherwise error
                if (execvp(pipe_arr[x][0], pipe_arr[x]) == -1) {
                    perror("shell_prj");
                }
                free(line);
                exit(EXIT_FAILURE);
            } else {
                //original/parent takes this branch
                //closes the old read
                if (pipe_from_prev != -1) {
                    close(pipe_from_prev);
                }
                //closes the current write
                //saves the read for the next iteration
                if (x < num_pipes - 1) {
                    close(pipe_to_next[1]);
                    pipe_from_prev = pipe_to_next[0];
                }
            } 
        }
        for (int x = 0; x < num_pipes; x++) {
            wait(NULL);
        }
    }
    free(line);
    return 0;
}