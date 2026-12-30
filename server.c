/*
  Whack-a-Mole game server
  Files required in the same folder:
    server.c
    index.html

  Windows MinGW compile:
    gcc server.c -o server.exe -lws2_32

  Run server.exe, then open:
    http://localhost:8000
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <winsock2.h>
#include <windows.h>

#pragma comment(lib, "ws2_32.lib")

#define PORT 8000
#define TOTAL_HOLES 9
#define MAX_TURNS 15
#define PAGE_SIZE 50000
#define REQUEST_SIZE 4096

static int score = 0;
static int best_score = 0;
static int turns = 0;
static int mole_pos = 0;
static int game_over = 0;
static char message[160] = "Click the mole to score a point!";
static char message_class[24] = "info";

static void reset_game(void) {
    score = 0;
    turns = 0;
    game_over = 0;
    mole_pos = rand() % TOTAL_HOLES;
    strcpy(message, "Find the mole and click its hole!");
    strcpy(message_class, "info");
}

/* Replace every occurrence of a token, with bounds checking. */
static int replace_all(char *buffer, size_t capacity,
                       const char *token, const char *replacement) {
    char result[PAGE_SIZE];
    size_t used = 0;
    size_t token_len = strlen(token);
    size_t replacement_len = strlen(replacement);
    const char *p = buffer;

    if (token_len == 0) return 0;

    while (*p) {
        const char *match = strstr(p, token);
        size_t chunk = match ? (size_t)(match - p) : strlen(p);

        if (used + chunk >= sizeof(result)) return 0;
        memcpy(result + used, p, chunk);
        used += chunk;
        p += chunk;

        if (!match) break;

        if (used + replacement_len >= sizeof(result)) return 0;
        memcpy(result + used, replacement, replacement_len);
        used += replacement_len;
        p += token_len;
    }

    if (used >= capacity) return 0;
    result[used] = '\0';
    memcpy(buffer, result, used + 1);
    return 1;
}

static int send_all(SOCKET client, const char *data, int length) {
    int sent_total = 0;
    while (sent_total < length) {
        int sent = send(client, data + sent_total, length - sent_total, 0);
        if (sent == SOCKET_ERROR || sent == 0) return 0;
        sent_total += sent;
    }
    return 1;
}

static void send_response(SOCKET client, const char *status,
                          const char *content_type, const char *body) {
    char header[512];
    int body_len = (int)strlen(body);
    int header_len = snprintf(header, sizeof(header),
        "HTTP/1.1 %s\r\n"
        "Content-Type: %s; charset=utf-8\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "Cache-Control: no-store\r\n\r\n",
        status, content_type, body_len);

    if (header_len > 0 && header_len < (int)sizeof(header)) {
        send_all(client, header, header_len);
        send_all(client, body, body_len);
    }
}

static void serve_game(SOCKET client) {
    char page[PAGE_SIZE];
    char grid[4096] = "";
    char item[160];
    char number[32];
    FILE *file;
    size_t bytes;
    int i;

    file = fopen("index.html", "rb");
    if (!file) {
        const char *error =
            "Cannot find index.html. Keep index.html in the same folder as server.exe.";
        send_response(client, "500 Internal Server Error", "text/plain", error);
        return;
    }

    bytes = fread(page, 1, sizeof(page) - 1, file);
    fclose(file);
    page[bytes] = '\0';

    for (i = 0; i < TOTAL_HOLES; i++) {
        if (i == mole_pos && !game_over) {
            snprintf(item, sizeof(item),
                "<a class=\"hole mole\" href=\"/?hit=%d\" aria-label=\"Mole\">🐹</a>", i);
        } else {
            snprintf(item, sizeof(item),
                "<a class=\"hole\" href=\"/?hit=%d\" aria-label=\"Hole %d\">🕳️</a>", i, i + 1);
        }

        if (strlen(grid) + strlen(item) + 1 >= sizeof(grid)) break;
        strcat(grid, item);
    }

    snprintf(number, sizeof(number), "%d", score);
    replace_all(page, sizeof(page), "{{SCORE}}", number);
    snprintf(number, sizeof(number), "%d", turns);
    replace_all(page, sizeof(page), "{{TURNS}}", number);
    snprintf(number, sizeof(number), "%d", MAX_TURNS);
    replace_all(page, sizeof(page), "{{MAX_TURNS}}", number);
    snprintf(number, sizeof(number), "%d", best_score);
    replace_all(page, sizeof(page), "{{BEST}}", number);
    replace_all(page, sizeof(page), "{{MSG_CLASS}}", message_class);
    replace_all(page, sizeof(page), "{{MESSAGE}}", message);
    replace_all(page, sizeof(page), "{{GRID}}", grid);

    send_response(client, "200 OK", "text/html", page);
}

static void handle_request(SOCKET client, const char *request) {
    if (strstr(request, "GET /?reset=1") != NULL) {
        reset_game();
        serve_game(client);
        return;
    }

    if (strstr(request, "GET /?hit=") != NULL) {
        const char *value = strstr(request, "GET /?hit=") + strlen("GET /?hit=");
        int selected = atoi(value);

        if (game_over) {
            strcpy(message, "Round finished. Press Restart Game to play again.");
            strcpy(message_class, "info");
        } else if (selected >= 0 && selected < TOTAL_HOLES) {
            turns++;

            if (selected == mole_pos) {
                score++;
                if (score > best_score) best_score = score;
                strcpy(message, "Great hit! You found the mole!");
                strcpy(message_class, "success");
            } else {
                strcpy(message, "Miss! Try to find the mole.");
                strcpy(message_class, "miss");
            }

            if (turns >= MAX_TURNS) {
                game_over = 1;
                snprintf(message, sizeof(message),
                    "Game over! Final score: %d. Press Restart Game to play again.", score);
                strcpy(message_class, "info");
            } else {
                mole_pos = rand() % TOTAL_HOLES;
            }
        }

        serve_game(client);
        return;
    }

    serve_game(client);
}

int main(void) {
    WSADATA wsa;
    SOCKET server_socket, client_socket;
    struct sockaddr_in server_address;
    int address_length = sizeof(server_address);
    char request[REQUEST_SIZE];

    srand((unsigned int)time(NULL));
    reset_game();

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("Winsock startup failed.\n");
        return 1;
    }

    server_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server_socket == INVALID_SOCKET) {
        printf("Could not create socket.\n");
        WSACleanup();
        return 1;
    }

    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_addr.s_addr = htonl(INADDR_ANY);
    server_address.sin_port = htons(PORT);

    if (bind(server_socket, (struct sockaddr *)&server_address,
             sizeof(server_address)) == SOCKET_ERROR) {
        printf("Bind failed. Port %d may already be in use.\n", PORT);
        closesocket(server_socket);
        WSACleanup();
        return 1;
    }

    if (listen(server_socket, 10) == SOCKET_ERROR) {
        printf("Listen failed.\n");
        closesocket(server_socket);
        WSACleanup();
        return 1;
    }

    printf("Whack-a-Mole server is running.\n");
    printf("Open http://localhost:%d in your browser.\n", PORT);
    printf("Keep this window open while playing. Press Ctrl+C to stop.\n");

    while (1) {
        client_socket = accept(server_socket,
            (struct sockaddr *)&server_address, &address_length);

        if (client_socket == INVALID_SOCKET) continue;

        memset(request, 0, sizeof(request));
        recv(client_socket, request, sizeof(request) - 1, 0);
        handle_request(client_socket, request);
        closesocket(client_socket);
    }

    closesocket(server_socket);
    WSACleanup();
    return 0;
}
    
