#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>
#include <sys/time.h>

#include <arpa/inet.h>
#include <sys/socket.h>

#define PORT 8080
#define WWW_ROOT "./www"

int server_fd;

typedef struct {
    char *extension;
    char *type;
} MimeType;

// Store supported file extensions and their corresponding MIME types
MimeType mime_types[] =
{
    {".html", "text/html"},
    {".htm", "text/html"},
    {".css", "text/css"},
    {".js", "application/javascript"},
    {".json", "application/json"},
    {".txt", "text/plain"},
    {".xml", "application/xml"},
    {".png", "image/png"},
    {".jpg", "image/jpeg"},
    {".jpeg", "image/jpeg"},
    {".gif", "image/gif"},
    {".webp", "image/webp" },
    {".ico", "image/x-icon"},
    {".svg", "image/svg+xml"},
    {".pdf", "application/pdf"},
    {".mp3", "audio/mpeg"},
    {".mp4", "video/mp4"},
    { NULL, NULL }
};

// Find the file type using the extension of the requested file
char* get_content_type(char *filename) {
    char *extension = strrchr(filename, '.');

    if(extension == NULL) {
        return "application/octet-stream";
    }

    for(int i = 0; mime_types[i].extension != NULL; i++) {
        if(strcmp(extension, mime_types[i].extension) == 0) {
            return mime_types[i].type;
        }
    }

    return "application/octet-stream";
}

// send() may not send everything at once, so keep sending until all data is transmitted
void send_all(int client_fd, const char *buffer, int size) {
    int total_sent = 0;

    while(total_sent < size) {
        int sent = send(client_fd,
                        buffer + total_sent,
                        size - total_sent,
                        0);

        if(sent <= 0) {
            return;
        }

        total_sent += sent;
    }
}

// Send a simple HTTP error response to the client
void send_error(int client_fd, int code, char *message) {
    char response[1024];

    snprintf(response, sizeof(response),
            "HTTP/1.1 %d %s\r\n"
            "Server: Simple-C-Server\r\n"
            "Content-Type: text/html\r\n"
            "Connection: close\r\n"
            "\r\n"
            "<html>"
            "<h1>%d - %s</h1>"
            "</html>",
            code,
            message,
            code,
            message);

    send_all(client_fd, response, strlen(response));
}

// Open the requested file and send it back to the client
// Read the file in chunks to avoid loading the entire file into memory.
void send_file(int client_fd, char *filename) {
    FILE *file = fopen(filename, "rb");

    if(file == NULL) {
        send_error(client_fd, 404, "Not Found");
        return;
    }

    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);    
    
    char header[1024];

    char *content_type = get_content_type(filename);

    snprintf(header, sizeof(header),
            "HTTP/1.1 200 OK\r\n"
            "Server: Simple-C-Server\r\n"
            "Connection: close\r\n"
            "Content-Type: %s\r\n"
            "Content-Length: %ld\r\n"
            "\r\n",
            content_type, size);


    send_all(client_fd, header, strlen(header));
    
    // Read and send the file in smaller chunks to reduce memory usage
    char file_buffer[4096];

    int bytes_read;

    while((bytes_read = fread(file_buffer, 1, sizeof(file_buffer), file)) > 0) {
        send_all(client_fd, file_buffer, bytes_read);    
    }

    fclose(file);
}

void send_response(int client_fd, char *path) {

    // Prevent requests trying to access files outside the web root folder
    if(strstr(path,"..") != NULL) {
        send_error(client_fd, 403, "Forbidden");
        return;
    }

    char filename[256];

    // Serve index.html when the root URL is requested
    if(strcmp(path, "/") == 0) {
        strcpy(filename, "index.html");
    }
    else {
        strncpy(filename, path + 1, sizeof(filename)-1);
        filename[sizeof(filename)-1] = '\0';
    }

    printf("Requested file: %s\n\n\n", filename);

    char full_path[300];

    // Combine the web root directory with the requested file name
    snprintf(full_path, sizeof(full_path),
        "%s/%s",
        WWW_ROOT,
        filename);

    send_file(client_fd, full_path);
}

// Handles an individual client request in a separate thread
void* handle_client(void* arg) {
    int client_fd = *(int*)arg;

    struct sockaddr_in client_addr;

    socklen_t addr_size = sizeof(client_addr);

    getpeername(client_fd,
                (struct sockaddr*)&client_addr,
                &addr_size);

    free(arg);

    char client_ip[INET_ADDRSTRLEN];


    inet_ntop(AF_INET,
              &client_addr.sin_addr,
              client_ip,
              sizeof(client_ip));

    char buffer[4096];

    int bytes_received = recv(client_fd, buffer, sizeof(buffer)-1, 0);

    if(bytes_received <= 0) {
        close(client_fd);
        return NULL;
    }

    buffer[bytes_received] = '\0';

    char log_msg[4300];
    snprintf(log_msg, sizeof(log_msg),
        "\nClient IP: %s\n"
        "\n------- HTTP REQUEST -------\n"
        "%s\n",
        client_ip, buffer);
    printf("%s", log_msg);

    char method[10];
    char path[256];
    char version[20];


    // Extract HTTP method, requested path, and protocol version from the request
    if(sscanf(buffer, "%9s %255s %19s", method, path, version) != 3) {
        send_error(client_fd, 400, "Bad Request");
        close(client_fd);
        return NULL;
    }

    // Ignore query parameters because they are not part of the file name
    char *query = strchr(path,'?');
    if(query != NULL) {
        *query = '\0';
    }

    // This server currently supports only GET requests
    if(strcmp(method,"GET") != 0) {
        send_error(client_fd,
                   501,
                   "Not Implemented");

        close(client_fd);

        return NULL;
    }

    printf("Serving request from %s\n",client_ip);

    send_response(client_fd, path);

    close(client_fd);

    return NULL;
}

void shutdown_server(int signal) {
    (void)signal;

    printf("\nServer shutting down...\n");
    close(server_fd);
    exit(0);
}

int main() {
    signal(SIGINT, shutdown_server);

    // Ignore SIGPIPE so writing to a client that closed its connection early
    // returns an error instead of killing the server
    signal(SIGPIPE, SIG_IGN);

    // Create a TCP socket for communication with clients
    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0) {
        printf("Server socket creation failed\n");
        return 1;
    }

    int opt = 1;

    // Allow the server to reuse the port immediately after restarting
    if(setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
    }
    
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    if(bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed");
        return 1;
    }

    if(listen(server_fd, 5) < 0){
        perror("Listen failed");
        return 1;
    }

    printf("===SERVER STARTED ON PORT %d===\n\n\n", PORT);

    // Keep accepting new client connections continuously
    while(1){
        printf("Waiting for client...\n");

        int new_client = accept(server_fd, NULL, NULL);

        if(new_client < 0) {
            perror("accept");
            continue;
        }

        int *client_fd = malloc(sizeof(int));

        if(client_fd == NULL) {
            perror("malloc");
            close(new_client);
            continue;
        }

        *client_fd = new_client;

        printf("Client Connected!\n");

        // Prevent clients from keeping connections open for too long
        struct timeval timeout;
        timeout.tv_sec = 5;
        timeout.tv_usec = 0;

        if(setsockopt(*client_fd,
                      SOL_SOCKET,
                      SO_RCVTIMEO,
                      &timeout,
                      sizeof(timeout)) < 0) {
            perror("setsockopt timeout");
        }

        pthread_t thread;

        // Create a new thread so multiple clients can be handled at the same time
        if(pthread_create(&thread, NULL, handle_client, client_fd) != 0) {
            printf("Thread creation failed\n");
            close(*client_fd);
            free(client_fd);
        }
        else {
            pthread_detach(thread);
        }
    }

    return 0;
}