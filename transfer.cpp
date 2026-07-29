#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define BUFFER_SIZE 4096

struct Config {
    bool is_client;
    int port = -1;
    std::string address = "";
    int timeout = -1;
    std::string input_file = "";
    std::string output_file = "";
};

void print_usage() {
    std::cerr << "Usage:\n"
              << "  Client: ./transfer -c -p [port] -a [address] [-w timeout] [-i input_file]\n"
              << "  Server: ./transfer -s -p [port] [-a address] [-w timeout] [-o output_file]\n";
    exit(EXIT_FAILURE);
}

void set_socket_timeout(int sock, int timeout) {
    if (timeout > 0) {
        struct timeval tv;
        tv.tv_sec = timeout;
        tv.tv_usec = 0;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tv, sizeof(tv));
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&tv, sizeof(tv));
    }
}

void run_client(const Config& cfg) {
    if (cfg.port == -1 || cfg.address.empty()) {
        std::cerr << "Error: Client needs -p [port] and -a [address].\n";
        exit(EXIT_FAILURE);
    }

    // input
    std::istream* in_stream = &std::cin;
    std::ifstream file_stream;
    if (!cfg.input_file.empty()) {
        file_stream.open(cfg.input_file, std::ios::binary);
        if (!file_stream.is_open()) {
            std::cerr << "Error: Open input file.\n";
            exit(EXIT_FAILURE);
        }
        in_stream = &file_stream;
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        std::cerr << "Error: Create socket.\n";
        exit(EXIT_FAILURE);
    }

    set_socket_timeout(sock, cfg.timeout);

    struct sockaddr_in serv_addr;
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(cfg.port);

    if (inet_pton(AF_INET, cfg.address.c_str(), &serv_addr.sin_addr) <= 0) {
        std::cerr << "Error: Wrong address.\n";
        exit(EXIT_FAILURE);
    }

    if (connect(sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        std::cerr << "Error: Connect to the server.\n";
        exit(EXIT_FAILURE);
    }

    char buffer[BUFFER_SIZE];
    while (in_stream->good()) {
        in_stream->read(buffer, BUFFER_SIZE);
        std::streamsize bytes_read = in_stream->gcount();
        if (bytes_read > 0) {
            ssize_t bytes_sent = send(sock, buffer, bytes_read, 0);
            if (bytes_sent < 0) {
                std::cerr << "Error: Send data.\n";
                break;
            }
        }
    }

    close(sock);
}

void run_server(const Config& cfg) {
    if (cfg.port == -1) {
        std::cerr << "Error: Server needs -p [port].\n";
        exit(EXIT_FAILURE);
    }

    // output
    std::ostream* out_stream = &std::cout;
    std::ofstream file_stream;
    if (!cfg.output_file.empty()) {
        file_stream.open(cfg.output_file, std::ios::binary);
        if (!file_stream.is_open()) {
            std::cerr << "Error: Output file is not created.\n";
            exit(EXIT_FAILURE);
        }
        out_stream = &file_stream;
    }

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == 0) {
        std::cerr << "Error: Create socket.\n";
        exit(EXIT_FAILURE);
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = cfg.address.empty() ? INADDR_ANY : inet_addr(cfg.address.c_str());
    address.sin_port = htons(cfg.port);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        std::cerr << "Error: Bind fails.\n";
        exit(EXIT_FAILURE);
    }

    if (listen(server_fd, 3) < 0) {
        std::cerr << "Error: Listen fails.\n";
        exit(EXIT_FAILURE);
    }

    int addrlen = sizeof(address);
    int new_socket = accept(server_fd, (struct sockaddr*)&address, (socklen_t*)&addrlen);
    if (new_socket < 0) {
        std::cerr << "Error: Accept fails.\n";
        exit(EXIT_FAILURE);
    }

    set_socket_timeout(new_socket, cfg.timeout);

    char buffer[BUFFER_SIZE];
    while (true) {
        ssize_t bytes_read = recv(new_socket, buffer, BUFFER_SIZE, 0);
        if (bytes_read > 0) {
            out_stream->write(buffer, bytes_read);
            out_stream->flush();
        } else if (bytes_read == 0) {
            // client disconnected
            break;
        } else {
            std::cerr << "Error or Timeout at reading data.\n";
            break;
        }
    }

    close(new_socket);
    close(server_fd);
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage();
    }

    Config cfg;
    std::string mode = argv[1];

    if (mode == "-c") {
        cfg.is_client = true;
    } else if (mode == "-s") {
        cfg.is_client = false;
    } else {
        std::cerr << "First argument has to be -c (client) or -s (server)\n";
        print_usage();
    }

    // parser
    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-p" && i + 1 < argc) {
            cfg.port = std::stoi(argv[++i]);
        } else if (arg == "-a" && i + 1 < argc) {
            cfg.address = argv[++i];
        } else if (arg == "-w" && i + 1 < argc) {
            cfg.timeout = std::stoi(argv[++i]);
        } else if (arg == "-i" && i + 1 < argc) {
            cfg.input_file = argv[++i];
        } else if (arg == "-o" && i + 1 < argc) {
            cfg.output_file = argv[++i];
        } else {
            std::cerr << "Uknown: " << arg << "\n";
            print_usage();
        }
    }

    if (cfg.is_client) {
        run_client(cfg);
    } else {
        run_server(cfg);
    }

    return 0;
}