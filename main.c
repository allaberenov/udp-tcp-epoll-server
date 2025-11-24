#include <stdio.h>
#include <sys/socket.h>
#include <stdlib.h>
#include <netinet/in.h>
#include <unistd.h>
#include <sys/epoll.h>

#define PORT 8989

int main() {
    int TCP_socket = socket(AF_INET, SOCK_STREAM, 0);
    int UDP_socket = socket(AF_INET, SOCK_DGRAM, 0);
    
    struct sockaddr_in addr;
    
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = INADDR_ANY;
    int epoll_create(50);

    if (bind(TCP_socket, (struct sockaddr*)&addr, sizeof(addr))) {
        perror("TCP bind");
        exit(1);
    }
    
    if (bind(UDP_socket, (struct sockaddr*)&addr, sizeof(addr))) {
        perror("UDP bind");
        exit(1);
    }
    
    if (listen(TCP_socket, SOMAXCONN) < 0) {
        perror("listen");
        exit(1);
    }

    struct sockaddr_in client_addr;
    int client_len = sizeof(client_addr);

    int client_fd = accept(TCP_socket, (struct sockaddr*)&client_addr,  &client_len);

    printf("Client connected!\n");

    while(1) {
        char buf[256];
        // ssize_t n = read(client_fd, buf, sizeof(buf));
        
        int flag = MSG_DONTWAIT;
        struct sockaddr_in receiver_sock;
        int receiver_len = sizeof(receiver_sock);
        int m = recvfrom(UDP_socket, buf, sizeof(buf), flag, (struct sockaddr*)&receiver_sock, &receiver_len);
        // if (n > 0) {
        //     write(1, buf, n);
        // }
        if (m > 0) {
            write(1, buf, m);
        }
    }

    close(client_fd);
    close(TCP_socket);
    close(UDP_socket);
    

    
}