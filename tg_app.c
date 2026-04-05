#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define CHAT_COUNT 3
#define MESSAGE_LEN_LIMIT 128
#define BUF_SIZE 2048

#define CHAT_LENGTH 10

struct chat {
        char data[CHAT_LENGTH][MESSAGE_LEN_LIMIT];
        int cur_msg_cnt;
        size_t start_idx;
};

struct chat chat_list[CHAT_COUNT] = {0};

int main() {
        int fd = open("/dev/telegram/helper", O_RDWR);
        if (fd < 0) {
                perror("Chat app: cannot connect to kernel module");
                return 1;
        }

        char cmd_buf[BUF_SIZE];
        printf("Chat app: started\n");
        while (true) {
                ssize_t len = read(fd, cmd_buf, BUF_SIZE - 1);
                if (len <= 0) {
                        usleep(1000);
                        continue;
                }

                cmd_buf[len] = '\0';
                if (!strncmp(cmd_buf, "READ", 4)) {
                        int chat_id;
                        if (sscanf(cmd_buf, "READ %d", &chat_id) != 1) {
                                write(fd, "FAILED\n", 7);
                                continue;
                        }

                        char content[BUF_SIZE] = {0};
                        if (chat_id >= 0 && chat_id < CHAT_COUNT) {
                                struct chat* cur = &chat_list[chat_id];
                                if (cur->cur_msg_cnt == 0) {
                                        strcpy(content, "[system] THIS CHAT IS EMPTY\n");
                                } else {
                                        for (size_t i = 0; i < cur->cur_msg_cnt; ++i) {
                                                size_t idx = (cur->start_idx + i) % CHAT_LENGTH;
                                                strncat(content, cur->data[idx], BUF_SIZE - strlen(content) - 2);
                                                strncat(content, "\n", BUF_SIZE - strlen(content) - 1);
                                        }
                                }
                        } else {
                                strcpy(content, "INVALID CHAT ID\n");
                        }
                        write(fd, content, strlen(content));


                } else if (!strncmp(cmd_buf, "WRITE", 5)) {
                        int chat_id;
                        char content[MESSAGE_LEN_LIMIT];
                        if (sscanf(cmd_buf, "WRITE %d %[^\n]", &chat_id, content) == 2) {
                                if (chat_id >= 0 && chat_id < CHAT_COUNT) {
                                        struct chat* cur = &chat_list[chat_id];
                                        size_t idx = (cur->start_idx + cur->cur_msg_cnt) % CHAT_LENGTH;
                    
                                        if (cur->cur_msg_cnt == CHAT_LENGTH) {
                                                cur->start_idx = (cur->start_idx + 1) % CHAT_LENGTH;
                                        } else {
                                                ++cur->cur_msg_cnt;
                                        }
                                        strncpy(cur->data[idx], content, MESSAGE_LEN_LIMIT - 1);
                                        cur->data[idx][MESSAGE_LEN_LIMIT - 1] = '\0';

                                        write(fd, "OK\n", 3);

                                } else {
                                        write(fd, "FAILED\n", 7);
                                }
                        } else {
                            write(fd, "FAILED\n", 7);
                        }
                }
        }
        return 0;
}
