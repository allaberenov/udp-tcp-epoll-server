#include <stdio.h>
#include <sys/socket.h>
#include <stdlib.h>
#include <netinet/in.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <time.h>
#include <signal.h>

int running = 1;

enum COMMANDS {
    TIME,
    STATS,
    SHUTDOWN,
    ECHO
};

enum PROTOCOLS {
    TCP,
    UDP
};

struct stats {
    size_t total_connections;
    size_t current_connections;
};

void get_time_str(char *out, size_t out_len) {
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    strftime(out, out_len, "%Y-%m-%d %H:%M:%S\n", &tm);
}

void get_stats_str(char *out, size_t out_len, struct stats* server_stats) {
    snprintf(out, out_len, "Total connections: %zu\nCurrent connections: %zu\n", server_stats->total_connections, server_stats->current_connections);
}

int analyze_command(char* buffer, ssize_t n) {
    if (n >= 5 && strncmp(buffer, "/time", 5) == 0) {
        return TIME;
    } else if (n >= 6 && strncmp(buffer, "/stats", 6) == 0) {
        return STATS;
    } else if (n >= 9 && strncmp(buffer, "/shutdown", 9) == 0) {
        return SHUTDOWN;
    } else if (n > 0 && buffer[0] != '/') {
        return ECHO;
    }
    return -1;
}

void close_sockets(int TCP_socket, int UDP_socket, int epoll_fd) {
    close(TCP_socket);
    close(UDP_socket);
    close(epoll_fd);
    running = 0;
}

void do_command(int socket_fd, char* buffer, ssize_t n, int protocol_type,
                struct sockaddr_in *sender, socklen_t sender_len, struct stats* stats) {
    int res = analyze_command(buffer, n);
    switch (res) {
        case TIME: 
            {
                char time_str[64];
                get_time_str(time_str, sizeof(time_str));
                char msg[128];
                int msglen = snprintf(msg, sizeof(msg), "%s", time_str);
                if (protocol_type == TCP) {
                    ssize_t w = write(socket_fd, msg, (size_t)msglen);
                    if (w < 0 && !(errno == EAGAIN || errno == EWOULDBLOCK)) {
                        perror("write");
                    }
                } else {
                    if (sender != NULL) {
                        ssize_t s = sendto(socket_fd, msg, (size_t)msglen, 0,
                                           (struct sockaddr*)sender, sender_len);
                        if (s < 0 && !(errno == EAGAIN || errno == EWOULDBLOCK)) {
                            perror("sendto");
                        }
                    }
                }
                break;
            }
        case STATS:
            {
                char response_buffer[BUFFER_SIZE];
                get_stats_str(response_buffer, BUFFER_SIZE, stats);
                if (protocol_type == TCP) {
                    ssize_t w = write(socket_fd, response_buffer, strlen(response_buffer));
                    if (w < 0 && !(errno == EAGAIN || errno == EWOULDBLOCK)) {
                        perror("write");
                    }
                } else if (protocol_type == UDP) {
                    if (sender != NULL) {
                        ssize_t s = sendto(socket_fd, response_buffer, strlen(response_buffer), 0,
                                        (struct sockaddr*)sender, sender_len);
                        if (s < 0 && !(errno == EAGAIN || errno == EWOULDBLOCK)) {
                            perror("sendto");
                        }
                    }
                }
                break;
            }
        case SHUTDOWN:
            { 
                printf("Shutdown command received\n");
                stats->total_connections = 0;
                stats->current_connections = 0;
                running = 0;
                break;
            }
        case ECHO:
            {
                if (protocol_type == TCP) {
                    ssize_t w = write(socket_fd, buffer, (size_t)n);
                    if (w < 0 && !(errno == EAGAIN || errno == EWOULDBLOCK)) {
                        perror("write");
                    }
                } else if (protocol_type == UDP) {
                    if (sender != NULL) {
                        ssize_t s = sendto(socket_fd, buffer, (size_t)n, 0,
                                        (struct sockaddr*)sender, sender_len);
                        if (s < 0 && !(errno == EAGAIN || errno == EWOULDBLOCK)) {
                            perror("sendto");
                        }
                    }
                }
                break;
            }
        default:
            fprintf(stderr, "Unknown command received: %.*s\n", (int)n, buffer);
            break;
    }
}

void disable_io_block(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        perror("fcntl F_GETFL");
        exit(1);
    }
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        perror("fcntl F_SETFL");
        exit(1);
    }
}

void proccess_TCP_request(struct epoll_event* event, int TCP_socket, int epoll_fd, struct stats* server_stats) {
    while (1)
    {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client = accept(TCP_socket, (struct sockaddr*)&client_addr,  &client_len);
        printf("TCP accept returned: %d\n", client);
        if (client < 0)
        {
            if (errno == EAGAIN)
            {
                printf("No more pending TCP connections\n");
                break;
            }
            else
            {
                perror("accept");
                exit(1);
            }
            
        }
        ++server_stats->total_connections;
        ++server_stats->current_connections;
        disable_io_block(client);

        struct epoll_event client_event;
        client_event.events = EPOLLIN;
        client_event.data.fd = client;
        if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client, &client_event) != 0) {
            perror("epoll_ctl can't add event following for client");
            exit(1);
        }
    }
}   

void proccess_UDP_request(struct epoll_event* __event, int UDP_socket, struct stats* server_stats) {
    while (1)
    {
        char buffer[BUFFER_SIZE];
        struct sockaddr_in sender_addr;
        socklen_t sender_len = sizeof(sender_addr);
        int flag = MSG_DONTWAIT;
        ssize_t n = recvfrom(UDP_socket, buffer, BUFFER_SIZE, flag, (struct sockaddr*)&sender_addr, &sender_len);
        printf("UDP recvfrom returned: %zd\n", n);
        if (n < 0)
        {
            if (errno == EAGAIN)
            {
                break;
            }
            else
            {
                perror("recvfrom");
                exit(1);
            }
            
        }
        if (n > 0)
        {
            do_command(UDP_socket, buffer, n, UDP, &sender_addr, sender_len, server_stats);
        }
    }
}


void process_epoll_event(struct epoll_event* event, int TCP_scoket, int UPD_socket, int epoll_fd, struct stats* server_stats) {
    if (event->data.fd == TCP_scoket) {
        printf("Processing TCP request\n");
        proccess_TCP_request(event, TCP_scoket, epoll_fd, server_stats);
    } else if (event->data.fd == UPD_socket) {
        printf("Processing UDP request\n");
        proccess_UDP_request(event, UPD_socket, server_stats);
    } else {
        printf("Processing client request\n");
        char buffer[BUFFER_SIZE];
        ssize_t n = read(event->data.fd, buffer, BUFFER_SIZE);
        
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return;
            } 
            perror("read");
            close(event->data.fd);
            return;
        }
        if (n == 0) {
            close(event->data.fd);
            --server_stats->current_connections;
            return;
        }
        buffer[n] = '\0';
        do_command(event->data.fd, buffer, n, TCP, NULL, 0, server_stats);
    }
}

int main() {
    struct stats server_stats = {0, 0};
    char buffer[BUFFER_SIZE];
    int TCP_socket = socket(AF_INET, SOCK_STREAM, 0);
    int UDP_socket = socket(AF_INET, SOCK_DGRAM, 0);
    disable_io_block(TCP_socket);
    disable_io_block(UDP_socket);

    struct sockaddr_in addr;
    
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = INADDR_ANY;

    int epoll_fd = epoll_create(1);
    if (epoll_fd < 0) {
        perror("epoll_create");
        exit(1);
    }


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
    printf("Server started on port %d\n", PORT);

    ////////////////////Event adding///////////////////////////////////
    struct epoll_event ev;
    ev.events = EPOLLIN;
    ev.data.fd = TCP_socket;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, TCP_socket, &ev) != 0) {
        perror("epoll_ctl can't add event following for TCP");
        exit(1);
    }


    ev.events = EPOLLIN;
    ev.data.fd = UDP_socket;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, UDP_socket, &ev) != 0) {
        perror("epoll_ctl can't add event following for UDP");
        exit(1);
    }
    ///////////////////Events handling/////////////////////////////////////

    struct epoll_event pending_events[MAX_PENDING_EVENTS_COUNT];
    int available = 1;
    while(available) {
        int pending_events_count = epoll_wait(epoll_fd, pending_events, MAX_PENDING_EVENTS_COUNT, -1);
        printf("Pending events count: %d\n", pending_events_count);
        for (size_t i = 0; i < pending_events_count; ++i) {
            process_epoll_event(&pending_events[i], TCP_socket, UDP_socket, epoll_fd, &server_stats);
            if (!running) {
                close_sockets(TCP_socket, UDP_socket, epoll_fd);
                available = 0;
                printf("Server shutting down\n");
                break;
            }
        }
    }
    return 0;       
}