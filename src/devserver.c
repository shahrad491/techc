#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <time.h>
#include <sys/select.h>
#include <errno.h>

#define MAX_SSE_CLIENTS 10
static int sse_clients[MAX_SSE_CLIENTS];
static int sse_client_count = 0;

#define BUFFER_SIZE 8192

static const char *get_mime_type(const char *path) {
    const char *ext = strrchr(path, '.');
    if (!ext) return "application/octet-stream";
    
    if (strcmp(ext, ".html") == 0) return "text/html";
    if (strcmp(ext, ".css") == 0) return "text/css";
    if (strcmp(ext, ".js") == 0) return "application/javascript";
    if (strcmp(ext, ".wasm") == 0) return "application/wasm";
    if (strcmp(ext, ".png") == 0) return "image/png";
    if (strcmp(ext, ".jpg") == 0 || strcmp(ext, ".jpeg") == 0) return "image/jpeg";
    if (strcmp(ext, ".gif") == 0) return "image/gif";
    if (strcmp(ext, ".svg") == 0) return "image/svg+xml";
    if (strcmp(ext, ".txt") == 0) return "text/plain";
    
    return "application/octet-stream";
}

static void send_response(int client_fd, int status, const char *status_text, 
                         const char *content_type, const char *body, size_t body_len) {
    char header[1024];
    time_t now = time(NULL);
    struct tm *tm_info = gmtime(&now);
    char date_buf[128];
    strftime(date_buf, sizeof(date_buf), "%a, %d %b %Y %H:%M:%S GMT", tm_info);
    
    int header_len = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Date: %s\r\n"
        "Server: TechC-DevServer/1.0\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n"
        "Cache-Control: no-cache\r\n"
        "\r\n",
        status, status_text, date_buf, content_type, body_len);
    
    write(client_fd, header, header_len);
    if (body && body_len > 0) {
        write(client_fd, body, body_len);
    }
}

static void send_file(int client_fd, const char *filepath) {
    int fd = open(filepath, O_RDONLY);
    if (fd < 0) {
        const char *msg = "404 Not Found";
        send_response(client_fd, 404, "Not Found", "text/plain", msg, strlen(msg));
        return;
    }
    
    struct stat st;
    fstat(fd, &st);
    
    char *content = malloc(st.st_size);
    if (!content) {
        close(fd);
        const char *msg = "500 Internal Server Error";
        send_response(client_fd, 500, "Internal Server Error", "text/plain", msg, strlen(msg));
        return;
    }
    
    read(fd, content, st.st_size);
    close(fd);
    
    const char *mime = get_mime_type(filepath);
    send_response(client_fd, 200, "OK", mime, content, st.st_size);
    
    free(content);
}

static void send_sse_event(int client_fd, const char *data) {
    char event[256];
    int len = snprintf(event, sizeof(event), "data: %s\n\n", data);
    write(client_fd, event, len);
}

static void handle_sse_request(int client_fd) {
    // Send SSE headers
    const char *headers = 
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/event-stream\r\n"
        "Cache-Control: no-cache\r\n"
        "Connection: keep-alive\r\n"
        "\r\n";
    
    write(client_fd, headers, strlen(headers));
    
    // Add to SSE clients list
    if (sse_client_count < MAX_SSE_CLIENTS) {
        sse_clients[sse_client_count++] = client_fd;
    }
}

static void handle_request(int client_fd) {
    char buffer[BUFFER_SIZE];
    ssize_t bytes_read = read(client_fd, buffer, sizeof(buffer) - 1);
    
    if (bytes_read <= 0) {
        close(client_fd);
        return;
    }
    
    buffer[bytes_read] = '\0';
    
    // Parse request line
    char method[16], path[512], version[16];
    sscanf(buffer, "%s %s %s", method, path, version);

    char *query = strchr(path, '?');
    if (query) {
        *query = '\0';
    }

    if (strstr(path, "..")) {
        const char *msg = "400 Bad Request";
        send_response(client_fd, 400, "Bad Request", "text/plain", msg, strlen(msg));
        close(client_fd);
        return;
    }
    
    // Handle SSE endpoint
    if (strcmp(path, "/events") == 0) {
        handle_sse_request(client_fd);
        return; // Don't close, keep connection open
    }
    
    // Default to index.html for root
    if (strcmp(path, "/") == 0) {
        strcpy(path, "/index.html");
    }
    
    // Build file path (serve from build/ directory)
    char filepath[1024];
    snprintf(filepath, sizeof(filepath), "build%s", path);
    
    printf("  %s %s -> %s\n", method, path, filepath);
    
    send_file(client_fd, filepath);
    close(client_fd);
}

void notify_reload() {
    // Send reload event to all connected SSE clients
    for (int i = 0; i < sse_client_count; i++) {
        send_sse_event(sse_clients[i], "reload");
    }
    
    // Clear client list (they'll reconnect)
    sse_client_count = 0;
}

int start_dev_server(int port) {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        return -1;
    }
    
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    // Set non-blocking
    fcntl(server_fd, F_SETFL, O_NONBLOCK);
    
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);
    
    if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(server_fd);
        return -1;
    }
    
    if (listen(server_fd, 10) < 0) {
        perror("listen");
        close(server_fd);
        return -1;
    }
    
    printf("📡 Dev server running at http://localhost:%d\n", port);
    printf("👀 Serving files from build/ directory\n");
    printf("   Press Ctrl+C to stop\n\n");
    
    while (1) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(server_fd, &readfds);
        
        struct timeval timeout;
        timeout.tv_sec = 0;
        timeout.tv_usec = 100000; // 100ms
        
        int activity = select(server_fd + 1, &readfds, NULL, NULL, &timeout);
        
        if (activity < 0 && errno != EINTR) {
            perror("select");
            break;
        }
        
        if (activity == 0) continue; // Timeout, no activity
        
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        
        int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
        if (client_fd < 0) {
            continue;
        }
        
        handle_request(client_fd);
    }
    
    close(server_fd);
    return 0;
}
