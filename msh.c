#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ARGS 64
#define MAX_CMDS 16

typedef struct  command_t {
    char *args[MAX_ARGS];

    char *file_in;
    char *file_out;
    char *file_err;
    int append_mode;

    struct command_t *next;

} command_t;

typedef struct {
    command_t *cmd_ptr[MAX_CMDS];
    int cmd_count;
    int is_background;
} pipeline_t;


void deal_input(char *args[], char *input);
void analysis_input(char *args[], pipeline_t *pipeline, command_t *head);
void deal_fd(command_t *command);
command_t *add_command(command_t cmd_data, command_t *head);
void free_pipeline(command_t **head);
void execute_pipeline(pipeline_t *info);
void execute_one_command(command_t *info);
void execute_two_command(pipeline_t *info);
void execute_multi_command(pipeline_t *info);

int main (void)
{
    while (1) {
        //进入my_shell死循环
        
        //打印提示符
        printf("\nmsh> ");
        fflush(stdout);

        //读取用户输入
        char user_input[LINE_MAX] = {0};
        int i_user_input = 0;
        char c_user_input = '\0';
        while (read(STDIN_FILENO, &c_user_input, 1) > 0 && c_user_input != '\n') {
            user_input[i_user_input++] = c_user_input;
        }
        user_input[i_user_input] = '\0';

        command_t *head = NULL;

        //把用户输入切割成命令和参数
        char *args[MAX_ARGS] = {0};
        
        //获得切好的字符串数组
        deal_input(args, user_input);

        //处理数据
        pipeline_t pipeline = {0};
        analysis_input(args, &pipeline, head);

        //拦截cd命令
        if (strcmp(pipeline.cmd_ptr[0]->args[0], "cd") == 0 && pipeline.cmd_count == 1) {

            //参数太多
            if (pipeline.cmd_ptr[0]->args[2] != NULL) {
                perror("too many arguments");
                continue;
            }

            //  cd  /cd ~
            char *home = NULL;
            if (pipeline.cmd_ptr[0]->args[1] == NULL) {
                home = getenv("HOME");
                if (chdir(home) == -1) {
                    perror("cd_HMOE_");
                    continue;
                }
                continue;
            }

            if (strcmp(pipeline.cmd_ptr[0]->args[1], "~") == 0) {
                home = getenv("HOME");
                if (chdir(home) == -1) {
                    perror("cd_HOME~");
                    continue;
                }
                continue;
            }

            //  cd -
            if (strcmp(pipeline.cmd_ptr[0]->args[1], "-") == 0) {
                if (chdir("..") == -1) {
                    perror("cd_pre");
                    continue;
                }
                continue;
            }

            //  cd path
            if (chdir(pipeline.cmd_ptr[0]->args[1]) == -1) {
                perror("cd_path");
                continue;
            }
            continue;
        }

        //拦截exit命令
        if (strcmp(pipeline.cmd_ptr[0]->args[0], "exit") == 0 && pipeline.cmd_count ==1) {
            exit(0);
        }

        //执行命令
        execute_pipeline(&pipeline);

        //释放链表     
        free_pipeline(&head);
    }
}

void deal_input(char *args[], char *input)
{
    int num = 0;
    char *saveptr = NULL;
    char *token = strtok_r(input, " ", &saveptr);
    while (token != NULL && num < MAX_ARGS) {
        args[num++] = token;
        token = strtok_r(NULL, " ", &saveptr);
    } 
    args[num] = NULL;
}
void analysis_input(char *args[], pipeline_t *pipeline, command_t *head)
{
    //初始化pipeline
    pipeline->cmd_ptr[0] = head;
    pipeline->cmd_count = 0;
    pipeline->is_background = 0;

    int read = 0;
    int write = 0;

    if (args[0] == NULL) {
        perror("非法的args");
        return;
    }

    command_t log_cmd = {0};

    while (true) {

        //截止一条命令

        if (args[read] == NULL) {

            if (log_cmd.args[0] == NULL) {
                perror("读取到空命令");
                return;
            }
            log_cmd.args[write] = NULL;
            pipeline->cmd_ptr[pipeline->cmd_count] = add_command(log_cmd, head);
            pipeline->cmd_count++;

            return;
        }

        if (strcmp(args[read], "|") == 0) {

            if (log_cmd.args[0] == NULL) {
                perror("读取到空命令");
                return;
            }
            log_cmd.args[write] = NULL;
            pipeline->cmd_ptr[pipeline->cmd_count] = add_command(log_cmd, head);
            pipeline->cmd_count++;
            read++;
            write = 0;
            log_cmd = (command_t){0};

            continue;
        }        

        //处理一个命令到log_cmd

            //      <
        if (strcmp(args[read], "<") == 0) {
            if (args[read + 1] != NULL) {
                log_cmd.file_in = args[read + 1];
                read += 2;
            } else {
                perror("Syntax error: expected file after >\n");
                read += 1;
            }
            continue;
        }

            //      >
        if (strcmp(args[read], ">") == 0) {
            if (args[read + 1] != NULL) {
                log_cmd.file_out = args[read + 1];
                log_cmd.append_mode = 0;
                read += 2;
            } else {
                perror("Syntax error: expected file after >\n");
                read += 1;
            }
            continue;
        }
        
            //      >>
        if (strcmp(args[read], ">>") == 0) {
            if (args[read + 1] != NULL) {
                log_cmd.file_out = args[read + 1];
                log_cmd.append_mode = 1;
                read += 2;
            } else {
                perror("Syntax error: expected file after >\n");
                read += 1;
            }
            continue;
        }

            //      2>
        if (strcmp(args[read], "2>") == 0) {
            if (args[read + 1] != NULL) {
                log_cmd.file_err = args[read + 1];
                read += 2;
            } else {
                perror("Syntax error: expected file after >\n");
                read += 1;
            }
            continue;
        }

        //处理一般字符串到args数组

        log_cmd.args[write] = args[read];
        write++;
        read++;
    }
}
void deal_fd(command_t *command)
{
    //      <
    if (command->file_in != NULL) {
        int fd = open(command->file_in, O_RDONLY);
        if (fd < 0) {
            perror("open error");
            exit(1);
        }
        dup2(fd, STDIN_FILENO);
        close(fd);
    }

    //      >/>>
    if (command->file_out != NULL) {
        int flags = O_WRONLY | O_CREAT;
        if (command->append_mode) {
            flags |= O_APPEND;
        } else {
            flags |= O_TRUNC;
        }
        int fd = open(command->file_out, flags, 0644);
        if (fd < 0) {
            perror("open error");
            exit(1);
        }
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }

    //      2>
    if (command->file_err != NULL) {
        int fd = open(command->file_err, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) {
            perror("open error");
            exit(1);
        }
        dup2(fd, STDERR_FILENO);
        close(fd);
    }
}
command_t *add_command(command_t cmd_data, command_t *head)
{
    //新建节点，分配内存
    command_t *new_cmd = calloc(1,sizeof(command_t));
    if (new_cmd == NULL) {
        perror("false in malloc, at make new node");
        return NULL;
    }

    //拷贝数据
    int cnt = 0;
    while (cmd_data.args[cnt] != NULL && cnt < MAX_ARGS) {
        new_cmd->args[cnt] = strdup(cmd_data.args[cnt]);
        if (!new_cmd->args[cnt]) {
            perror("false in malloc, at add_command");
            return NULL;
        }
        cnt++;
    }
    new_cmd->args[cnt] = NULL;

    if (cmd_data.file_in != NULL) {
        new_cmd->file_in = strdup(cmd_data.file_in);
        if (!new_cmd->file_in) {
            perror("false in malloc, at add_command");
            return NULL;
        }
    } else {
        new_cmd->file_in = NULL;
    }

    if (cmd_data.file_out != NULL) {
        new_cmd->file_out = strdup(cmd_data.file_out);
        if (!new_cmd->file_out) {
            perror("false in malloc, at add_command");
            return NULL;
        }
    } else {
        new_cmd->file_out = NULL;
    }

    if (cmd_data.file_err != NULL) {
        new_cmd->file_err = strdup(cmd_data.file_err);
        if (!new_cmd->file_err) {
            perror("false in malloc, at add_command");
            return NULL;
        }
    } else {
        new_cmd->file_err = NULL;
    }

    new_cmd->append_mode = cmd_data.append_mode;

    new_cmd->next = NULL;

    //连接到尾部
    if (head == NULL) {
        head = new_cmd;
        return new_cmd;
    }

    command_t *last_ptr = head;
    while (last_ptr != NULL) {
        last_ptr = last_ptr->next;
    }
    last_ptr = new_cmd;

    return new_cmd;
}
void free_pipeline(command_t **head)
{
    command_t *current = *head;
    command_t *next = NULL;

    while (current != NULL) {
        next = current->next;

        int count = 0;
        while (current->args[count] != NULL) {
            free(current->args[count]);
            count++;
        }
        free(current->file_in);
        free(current->file_out);
        free(current->file_err);
        free(current);

        current = next;
    }

    *head = NULL;
}
void execute_pipeline(pipeline_t *info)
{
    if (info->cmd_count == 0) {
        return;
    }

    if (info->cmd_count == 1) {
        execute_one_command(info->cmd_ptr[0]);
    } else {
        execute_two_command(info);
    }
}
void execute_one_command(command_t *info)
{
   int pid = fork();
   int child_status;

   if (pid == 0) {
       //处理重定向文件描述符
       deal_fd(info);

       //子进程内容
       int is_execvp = execvp(info->args[0], info->args);
       
       if (is_execvp == -1) {
           perror("false in execvp");
           exit(1);
       }
   } else if (pid > 0) {
       //父进程内容
       pid_t ret = waitpid(pid, &child_status, 0);

       if (ret == -1) {
           perror("false in waitpid");
           return;
       }

       //检查子进程是否正常退出
       if (!WIFEXITED(child_status)) {
           perror("child false exit");
           exit(3);
       }
   } else {
        perror("false in fork");
   }
}
void execute_two_command(pipeline_t *info)
{
    int pipefd[2];

    if (pipe(pipefd) == -1) {
        perror("false in pipe");
        return;
    }

    int child1_status;
    pid_t cpid1 = fork();
    if (cpid1 == -1) {
        perror("false in fork1");
        return;
    }

    if (cpid1 == 0) {
        //子进程1内容
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);

        deal_fd(info->cmd_ptr[0]);

        int is_execvp1 = execvp(info->cmd_ptr[0]->args[0], info->cmd_ptr[0]->args);

        if (is_execvp1 == -1) {
            perror("false in execvp left cmd");
            exit(1);
        }
    }

    int child2_status;
    pid_t cpid2 = fork();
    if (cpid2 == -1) {
        perror("false in fork2");
        return;
    }

    if (cpid2 == 0) {
        //子进程2内容
        close(pipefd[1]);
        dup2(pipefd[0], STDIN_FILENO);

        deal_fd(info->cmd_ptr[1]);

        int is_execvp2 = execvp(info->cmd_ptr[1]->args[0], info->cmd_ptr[1]->args);

        if (is_execvp2 == -1) {
            perror("false in execvp right cmd");
            exit(1);
        }
    }

    close(pipefd[0]);
    close(pipefd[1]);
    pid_t ret1 = waitpid(cpid1, &child1_status, 0);
    pid_t ret2 = waitpid(cpid2, &child2_status, 0);

    if (ret1 == -1 || ret2 == -1) {
        perror("false in wait child");
        return;
    }
}