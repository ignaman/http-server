#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <iostream>
#include <string>
#include <sstream>
struct sockaddr_in addr;

void send_404(int client_fd){
    std::string not_found = 
    "HTTP/1.1 404 Not Found\r\n"
    "Content-Type: text/plain\r\n"
    "Content-Length: 9\r\n"
    "Connection: close\r\n"
    "\r\n"
    "Not Found";
    write(client_fd, not_found.c_str(), not_found.size());
}

void send_400(int client_fd){
    std::string bad_request = 
    "HTTP/1.1 400 Bad Request\r\n"
    "Content-Type: text/plain\r\n"
    "Content-Length: 11\r\n"
    "Connection: close\r\n"
    "\r\n"
    "Bad Request";
    write(client_fd, bad_request.c_str(), bad_request.size());
}

void serve_file(int client_fd, std::string filename, std::string content_type){
    int file_fd = open(filename.c_str() , O_RDONLY);
    if(file_fd < 0){
        perror("open failed");
        send_404(client_fd);
        return;
    }

    struct stat st;
    if(fstat(file_fd, &st) < 0){
        perror("fstat failed");
        close(file_fd);
        send_404(client_fd);
        return;
    }

    
    std::string header = 
    "HTTP/1.1 200 OK\r\n"
    "Content-Type: " + content_type + "\r\n"
    "Content-Length: " + std::to_string(st.st_size) + "\r\n"
    "Connection: close\r\n"
    "\r\n";

    write(client_fd, header.c_str(), header.size());
    sendfile(client_fd, file_fd, NULL, st.st_size);
    close(file_fd);
}

int main(){
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    
    if(server_fd < 0){
        perror("socket failed");
        return 1;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(8080);
    if(bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0){
        perror("bind failed");
        close(server_fd);
        return 1;
    }

    if(listen(server_fd, 10) < 0){
        perror("listen failed");
        close(server_fd);
        return 1;   
    }
    
    while(true){
        int client_fd = accept(server_fd, NULL, NULL);
        if(client_fd < 0){
            perror("accept failed");
            continue;
        }
        char buffer[4096];
        int bytes_read = read(client_fd, buffer, sizeof(buffer)-1);
        if(bytes_read <= 0){
            perror("read failed");
            close(client_fd);
            continue;
        }

        buffer[bytes_read] ='\0';
        std::string request(buffer);
        std::cout<<request<<'\n';
        std::istringstream stream(request);
        std::string method;
        std::string path;
        stream >> method >> path;

        if(method != "GET"){
            send_400(client_fd);
            close(client_fd);
            continue;
        }

        if(path.find("..") != std::string::npos || path[0] != '/'){
            send_400(client_fd);
            close(client_fd);
            continue;
        }

        
        size_t q_pos = path.find('?');
        if(q_pos != std::string::npos)
            path = path.substr(0, q_pos);
        
        if(path == "/")
            path = "/index.html";
       
        path = "public" + path;
        serve_file(client_fd, path, "text/html; charset=utf-8");
        close(client_fd);

    }
}