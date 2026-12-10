#include "../include/net.h"
#include "../include/terminal.h"

// Simple HTTP client request generator
void send_http_get_request(const char *host, const char *path) {
    char http_request[512];
    int offset = 0;

    // Construct standard HTTP/1.1 GET request string
    // Format: GET [path] HTTP/1.1\r\nHost: [host]\r\nConnection: close\r\n\r\n
    
    // Simple manual string formatting to avoid heavy libc dependencies in kernel space
    const char *method = "GET ";
    const char *http_ver = " HTTP/1.1\r\nHost: ";
    const char *headers = "\r\nConnection: close\r\n\r\n";

    // Copy method
    for (int i = 0; method[i] != '\0' && offset < 510; i++) {
        http_request[offset++] = method[i];
    }
    // Copy path
    for (int i = 0; path[i] != '\0' && offset < 510; i++) {
        http_request[offset++] = path[i];
    }
    // Copy HTTP version and Host header prefix
    for (int i = 0; http_ver[i] != '\0' && offset < 510; i++) {
        http_request[offset++] = http_ver[i];
    }
    // Copy host
    for (int i = 0; host[i] != '\0' && offset < 510; i++) {
        http_request[offset++] = host[i];
    }
    // Copy trailing headers and double newline
    for (int i = 0; headers[i] != '\0' && offset < 510; i++) {
        http_request[offset++] = headers[i];
    }
    http_request[offset] = '\0';

    terminal_print("[Net] HTTP GET request constructed:\n");
    terminal_print(http_request);
}
