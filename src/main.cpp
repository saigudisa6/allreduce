#include <iostream>
#include "Node.hpp"


int main(int args, char* argv[]) {
    if (args < 2) {
        std::cout << "Usage: " << argv[0] << " <node_id>" << std::endl;
        return 1;
    }

    int node_id = atoi(argv[1]);
    int num_nodes = atoi(argv[2]);
    std::vector<int> curr_node_data;
    for(int i = 0; i < num_nodes; i++){
        curr_node_data.push_back(i+1);
    }

    Node node = Node(node_id,curr_node_data);

    int port = 8080 + node_id;
    std::cout << "Starting Node_" << node_id << " on port " << port << std::endl;

    node.all_reduce();

    std::cout << "Node_" << node_id << " finished all_reduce" << std::endl;
    std::cout << "Node_" << node_id << " final data after all_reduce: ";

    std::vector<int> final_data = node.get_current_data();
    for (int i = 0; i < num_nodes; i++) {
        std::cout << final_data[i] << " ";
    }
    std::cout << std::endl;

    return 0;
}
