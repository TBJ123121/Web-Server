#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <unistd.h>
#include <csignal>
#include <cstring>
#include <cerrno>
#include <iostream>
#include <arpa/inet.h>

using namespace std;

namespace 
{
    //建立listen socket
    int create_listen_socket(uint16_t port){
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        if(fd < 0){
            perror("socket");
            return -1;
        }

        int yes = 1;
        if(setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0){
            perror("setsocketopt SO_REUSEADDR");
            close(fd);
            return -1;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons(port);

        if(bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0){
            perror("bind");
            close(fd);
            return -1;
        }

        if(listen(fd, 128) < 0){
            perror("listen");
            close(fd);
            return -1;
        }

        return fd;
    }

    //處理單一client
    void handle_client(int cfd){
        char buf[4096];
        //讀取http request
        ssize_t n = recv(cfd, buf, sizeof(buf)-1, 0);
        buf[n] = '\0';
        const char* end = static_cast<const char*>(memchr(buf, '\n', n));
        if(end){
            string first_line(buf, end - buf);
            cerr << "[req] " << first_line << "\n";
        }

        //建立http server回應內容
            // HTTP Response Header：
            // HTTP/1.1 200 OK → 表示成功。
            // Content-Type: text/plain → 告訴瀏覽器這是純文字
            // Connection: close → 回傳完就關閉 TCP 連線
            // Content-Length → body 的長度

        string body = "Hello from webserver\n";
        string resp;
        resp.reserve(128 + body.size());
        resp += "HTTP/1.1 200 OK\r\n";
        resp += "Content-Type: text/plain; charset=utf-8\r\n";
        resp += "Connection: close\r\n";
        resp += "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n";
        resp += body;

        //回傳response
        const char* p = resp.data();
        size_t remaining = resp.size();
        while(remaining > 0){
            ssize_t sent = send(cfd, p, remaining, 0);
            if(sent < 0){
                if(errno == EINTR) continue;
                perror("send");
            }
            p += sent;
            remaining -= static_cast<size_t>(sent);
        }
        shutdown(cfd, SHUT_RDWR);
        close(cfd);
    } 
} // namespace 


int main(int argc, char **argv){
    //防止client提早斷線
    signal(SIGPIPE, SIG_IGN);
    
    int socketfd = 0;
    uint16_t port = 8080;
    if(argc >= 2){
        port = static_cast<uint16_t>(stoi(argv[1]));
    }

    int lisfd = create_listen_socket(port);
    if(lisfd < 0) return -1;

    cout << "Listent on http://0.0.0.0:" << port << "\n";
    //等待與處理連線
    while(true){
        sockaddr_in cli{};
        socklen_t len = sizeof(cli);
        int cfd = accept(lisfd, reinterpret_cast<sockaddr*>(&cli), &len);

        if(cfd < 0){
            if (errno == EINTR) continue;
            perror("accept");             
            break;   
        }

        char ip[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &cli.sin_addr, ip, sizeof(ip));
        cerr << "[conn] " << ip << ":" << ntohs(cli.sin_port) << "\n";

        handle_client(cfd);
    }

    close(lisfd);
    return 0;

}
