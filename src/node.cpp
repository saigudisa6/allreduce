#include "Node.hpp"
#include <iostream>
#include <thread>
#include <chrono>

Node::Node(int id, std::vector<int> initial_data) 
    : id_(id), data_(std::move(initial_data)) {}

int Node::get_id() const {
    return id_;
}

std::vector<int> Node::get_current_data() const {
    return data_; 
}

bool Node::send_val(SOCKET sock, int index, int value) {
    // Protocol: [Index (4 bytes)] [Value (4 bytes)]
    int buffer[2];
    buffer[0] = htonl(index);
    buffer[1] = htonl(value);

    int sent = send(sock, reinterpret_cast<const char*>(buffer), sizeof(buffer), 0);
    return (sent == sizeof(buffer));
}

bool Node::recv_val(SOCKET sock, int& out_index, int& out_value) {
    int buffer[2];
    int received = recv(sock, reinterpret_cast<char*>(buffer), sizeof(buffer), 0); // BLOCKING RECV
    
    if (received != sizeof(buffer)) return false;

    out_index = ntohl(buffer[0]);
    out_value = ntohl(buffer[1]);
    return true;
}

SOCKET Node::start_server(int port) {
    SOCKET sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) return INVALID_SOCKET;

    int opt = 1;
    ::setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY; 
    addr.sin_port = ::htons(port);

    // Using ::bind to avoid conflict with std::bind from <functional> (via <thread>)
    if (::bind(sock, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "Bind failed on port " << port << " Err: " << WSAGetLastError() << std::endl;
        ::closesocket(sock);
        return INVALID_SOCKET;
    }

    if (::listen(sock, 1) == SOCKET_ERROR) {
        ::closesocket(sock);
        return INVALID_SOCKET;
    }
    
    return sock; 
}

SOCKET Node::connect_to_server(int port) {
    SOCKET sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) return INVALID_SOCKET;

    sockaddr_in addr;
    addr.sin_family = AF_INET;
    ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    addr.sin_port = ::htons(port);

    // Infinite retry loop until connection is established
    while (::connect(sock, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    return sock;
}

void Node::scatter_reduce(SOCKET conn_to_prev, SOCKET conn_to_next, SOCKET listener) {
    std::cout << "Node " << id_ << " Connected. Ring established.\n";
    int num_nodes = data_.size();
    // --- Algo ---
    int curr_send_idx = id_;
    
    for(int i = 0; i < num_nodes - 1; i++){
        // Send our value for the current index to the next node
        if (!send_val(conn_to_next, curr_send_idx, data_[curr_send_idx])) {
            std::cerr << "Send failed iter " << i << "\n";
            break;
        }

        // Determine what index we will receive next 
        // Logic: if I am node 0. I send idx 0. I receive idx 3 (from node 3).
        // Actually we just read whatever comes
        int recv_idx, received_value;
        if (!recv_val(conn_to_prev, recv_idx, received_value)) {
             std::cerr << "Recv failed iter " << i << "\n";
             break;
        }

        // Accumulate
        data_[recv_idx] += received_value;

        // The index we just received is the one we should send next (in Ring All-Reduce)
        curr_send_idx = (curr_send_idx - 1 + num_nodes) % num_nodes;
        
        // Debug
        std::cout << "Node " << id_ << " step " << i << ": Added " << received_value << " to idx " << recv_idx << "\n";
    }

    std::cout << "Finished ScatterReduce for Node " << id_ << std::endl;
}

void Node::all_gather(SOCKET conn_to_prev, SOCKET conn_to_next, SOCKET listener) {
    int num_nodes = data_.size();
    int curr_idx = (id_ + 1) % num_nodes;
    
    for(int i = 0; i < num_nodes; i++){
        if(!send_val(conn_to_next, curr_idx, data_[curr_idx])){
            std::cerr << "Send failed in all_gather iter " << i << "\n";
            break;
        }

        int recv_idx, received_value;
        if(!recv_val(conn_to_prev, recv_idx, received_value)){
            std::cerr << "Recv failed in all_gather iter " << i << "\n";
            break;
        }

        data_[recv_idx] = received_value;
        curr_idx = (curr_idx - 1 + num_nodes) % num_nodes;
    }

    std::cout << "Finished AllGather for Node " << id_ << std::endl;
}

void Node::all_reduce() {
    WSADATA wsaData;
    if (::WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed." << std::endl;
        return;
    }

    int num_nodes = data_.size(); 
    int my_port = 8000 + id_;
    int next_port = 8000 + (id_ + 1) % num_nodes;

    SOCKET listener;
    SOCKET conn_to_next;
    SOCKET conn_to_prev;

    if(id_ % 2 == 0){
        // accept connection from prev first if even
        listener = start_server(my_port);
        if (listener == INVALID_SOCKET) {
            std::cerr << "Node " << id_ << " failed to start listener.\n";
            return;
        }

        // ::accept logic
        conn_to_prev = ::accept(listener, NULL, NULL);

        // connect to next
        conn_to_next = connect_to_server(next_port);
    } else {
        // connect to next first if odd
        conn_to_next = connect_to_server(next_port);

        // accept connection from prev
        listener = start_server(my_port);
        if (listener == INVALID_SOCKET) {
            std::cerr << "Node " << id_ << " failed to start listener.\n";
            return;
        }

        conn_to_prev = ::accept(listener, NULL, NULL);
    }
    

    if (conn_to_prev == INVALID_SOCKET || conn_to_next == INVALID_SOCKET) {
        std::cerr << "Node " << id_ << " connection failed.\n";
        return;
    }

    scatter_reduce(conn_to_prev, conn_to_next, listener);

    std::cout << "Node " << id_ << " finished scatter_reduce" << std::endl;
    for(int i = 0; i < num_nodes; i++){
        std::cout << "Node " << id_ << " data[" << i << "] = " << data_[i] << std::endl;
    }
    all_gather(conn_to_prev, conn_to_next, listener);

    std::cout << "Node " << id_ << " finished all_gather" << std::endl;
    closesocket(conn_to_next);
    closesocket(conn_to_prev);
    closesocket(listener);
    WSACleanup();
}