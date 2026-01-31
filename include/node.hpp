#pragma once

#include <vector>
#include <queue>
#include <mutex>

#include <winsock2.h> // For SOCKET
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")

class Node {
public:
    Node(int id, std::vector<int> initial_data);

    // Get the ID of the node
    int get_id() const;

    // Get the current held data
    std::vector<int> get_current_data() const;

    // Simulate receiving a message (thread-safe push to inbox)
    void receive(const std::vector<int>& data);

    // this fn starts the algo
    void scatter_reduce(SOCKET conn_to_prev, SOCKET conn_to_next, SOCKET listener);
    void all_gather(SOCKET conn_to_prev, SOCKET conn_to_next, SOCKET listener);
    void all_reduce();

    // Connection Helpers
    SOCKET start_server(int port);
    SOCKET connect_to_server(int port);
    
    // Data Transfer Helpers
    bool send_val(SOCKET sock, int idx, int val);
    bool recv_val(SOCKET sock, int& idx, int& val);

private:
    int id_;
    std::vector<int> data_;
};
