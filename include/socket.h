#ifndef SOCKET_H
#define SOCKET_H

#define AF_INET 2
#define SOCK_STREAM 1
#define IPPROTO_TCP 6

struct sockaddr_in {
    unsigned short sin_family;
    unsigned short sin_port;
    unsigned int   sin_addr;
    unsigned char  sin_zero[8];
};

int socket_create(int domain, int type, int protocol);
int socket_connect(int sockfd, const struct sockaddr_in *addr, int addrlen);
int socket_send(int sockfd, const void *buf, int len, int flags);
int socket_recv(int sockfd, void *buf, int len, int flags);
void socket_close(int sockfd);

#endif
