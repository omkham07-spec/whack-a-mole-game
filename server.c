#FFFFFF#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <winsock2.h>
#include <windows.h>

#pragma comment(lib, "ws2_32.lib")

#define PORT 8000
#define TOTAL_HOLES 9
#define MAX_TURNS 15

int score = 0;
int high_score = 0;
int turns = 0;
int mole_pos = 0;
char message[128] = "Click the mole to whack it!";
int is_miss = 0;

void reset_game() {
    score = 0;
    turns = 0;
    mole_pos = rand() % TOTAL_HOLES;
    strcpy(message, "New Game! Whack the mole!");
    is_miss = 0;
}

void replace_placeholder(char *str, const char *placeholder, const char *replacement) {
    char buffer[16384];
    char *pos = strstr(str, placeholder);
    if (!pos) return;

    int prefix_len = pos - str;
    strncpy(buffer, str, prefix_len);
    buffer[prefix_len] = '\0';

    strcat(buffer, replacement);
    strcat(buffer, pos + strlen(placeholder));
    strcpy(str, buffer);
}

void serve_css(SOCKET client) {
    FILE *file = fopen("style.css", "rb");
    if (!file) {
        const char *not_found = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n";
        send(client, not_found, strlen(not_found), 0);
        return;
    }

    fseek(file, 0, SEEK_END);
    long fsize = ftell(file);
    fseek(file, 0, SEEK_SET);

    char *css_content = malloc(fsize + 1);
    fread(css_content, 1, fsize, file);
    fclose(file);
    css_content[fsize] = '\0';

    char header[256];
    sprintf(header, "HTTP/1.1 200 OK\r\nContent-Type: text/css\r\nContent-Length: %ld\r\n\r\n", fsize);
    send(client, header, strlen(header), 0);
    send(client, css_content, fsize, 0);
    free(css_content);
}

void serve_game(SOCKET client) {
    FILE *file = fopen("index.html", "rb");
    if (!file) {
        const char *err = "HTTP/1.1 500 Internal Server Error\r\n\r\nMissing index.html in folder!";
        send(client, err, strlen(err), 0);
        return;
    }

    fseek(file, 0, SEEK_END);
    long fsize = ftell(file);
    fseek(file, 0, SEEK_SET);

    char page[16384];
    if (fsize >= sizeof(page)) fsize = sizeof(page) - 1;
    fread(page, 1, fsize, file);
    fclose(file);
    page[fsize] = '\0';

    char grid_html[4096] = "";
    char hole_buf[512];
    int game_over = (turns >= MAX_TURNS);

    for (int i = 0; i < TOTAL_HOLES; i++) {
        if (game_over) {
            sprintf(hole_buf, "<div class='hole'>%s</div>", (i == mole_pos) ? "<span class='mole'>🐹</span>" : "");
        } else if (i == mole_pos) {
            sprintf(hole_buf, "<a href='/?hit=%d' class='hole'><span class='mole'>🐹</span></a>", i);
        } else {
            sprintf(hole_buf, "<a href='/?hit=%d' class='hole'></a>", i);
        }
        strcat(grid_html, hole_buf);
    }

    char num_buf[32];
    sprintf(num_buf, "%d", score);
    replace_placeholder(page, "{{SCORE}}", num_buf);

    sprintf(num_buf, "%d", turns);
    replace_placeholder(page, "{{TURNS}}", num_buf);

    sprintf(num_buf, "%d", MAX_TURNS);
    replace_placeholder(page, "{{MAX_TURNS}}", num_buf);

    sprintf(num_buf, "%d", high_score);
    replace_placeholder(page, "{{BEST}}", num_buf);

    replace_placeholder(page, "{{MSG_CLASS}}", is_miss ? "miss" : "");
    replace_placeholder(page, "{{MESSAGE}}", game_over ? "Game Over! Click Restart to play again." : message);
    replace_placeholder(page, "{{GRID}}", grid_html);

    char header[256];
    sprintf(header, "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=UTF-8\r\nContent-Length: %zu\r\n\r\n", strlen(page));
    send(client, header, strlen(header), 0);
    send(client, page, strlen(page), 0);
}

int main() {
    srand((unsigned int)time(NULL));
    reset_game();

    WSADATA wsa;
    SOCKET server_fd, client_fd;
    struct sockaddr_in server, client;
    int c = sizeof(struct sockaddr_in);

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("Failed to initialize Winsock.\n");
        return 1;
    }

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = INADDR_ANY;
    server.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&server, sizeof(server)) == SOCKET_ERROR) {
        printf("Bind failed. Make sure port %d is free.\n", PORT);
        return 1;
    }

    listen(server_fd, 3);
    printf("Whack-a-Mole server running at http://localhost:%d\n", PORT);
    printf("Make sure index.html and style.css are in the same folder as server.exe!\n");

    ShellExecute(NULL, "open", "http://localhost:8000", NULL, NULL, SW_SHOWNORMAL);

    char buffer[2048];
    while ((client_fd = accept(server_fd, (struct sockaddr *)&client, &c)) != INVALID_SOCKET) {
        int recv_size = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        if (recv_size > 0) {
            buffer[recv_size] = '\0';

            if (strncmp(buffer, "GET /style.css", 14) == 0) {
                serve_css(client_fd);
            } else {
                if (strstr(buffer, "GET /?reset=1") != NULL) {
                    reset_game();
                } else {
                    char *hit_ptr = strstr(buffer, "GET /?hit=");
                    if (hit_ptr != NULL && turns < MAX_TURNS) {
                        int clicked_hole = atoi(hit_ptr + 10);
                        turns++;

                        if (clicked_hole == mole_pos) {
                            score += 10;
                            if (score > high_score) high_score = score;
                            strcpy(message, "BONK! +10 Points!");
                            is_miss = 0;
                        } else {
                            strcpy(message, "Missed! Too slow!");
                            is_miss = 1;
                        }

                        int next_hole;
                        do {
                            next_hole = rand() % TOTAL_HOLES;
                        } while (next_hole == mole_pos);
                        mole_pos = next_hole;
                    }
                }
                serve_game(client_fd);
            }
        }
        closesocket(client_fd);
    }

    closesocket(server_fd);
    WSACleanup();
    return 0;
}
