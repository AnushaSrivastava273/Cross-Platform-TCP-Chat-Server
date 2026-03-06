#include <algorithm>
#include <cstring>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
// Link Winsock library in MSVC (MinGW requires `-lws2_32` in Makefile)
#pragma comment(lib, "ws2_32.lib")
// Windows uses closesocket instead of close
#define close_socket closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#define close_socket close
#endif

#define DEFAULT_PORT 8080
#define MAX_LENGTH 4096

// Structure to hold client information
struct Client {
  int socket;
  std::string username;
};

// Global variables
std::vector<Client> clients;
std::mutex clients_mutex;

// Function to safely send all data (handles partial writes)
bool send_all(int socket, const std::string &message) {
  int total_sent = 0;
  int length = message.length();
  const char *data = message.c_str();

  while (total_sent < length) {
    int sent = send(socket, data + total_sent, length - total_sent, 0);
    if (sent <= 0) {
      return false;
    }
    total_sent += sent;
  }
  return true;
}

// Function to broadcast a message to all clients except the sender
void broadcast_message(const std::string &message, int sender_socket) {
  std::lock_guard<std::mutex> lock(clients_mutex);
  for (const auto &client : clients) {
    if (client.socket != sender_socket) {
      send_all(client.socket, message);
    }
  }
  std::cout << message; // Log to server console
}

// Function to receive exactly a line or message ending with newline
std::string receive_message(int socket) {
  std::string msg;
  char c;
  while (true) {
    int bytes_received = recv(socket, &c, 1, 0);
    if (bytes_received <= 0) {
      return ""; // Client disconnected or error
    }
    msg += c;
    if (c == '\n') {
      break; // End of message
    }
  }
  return msg;
}

// Handles individual client connections
void handle_client(int client_socket) {
  // 1. Receive initial username
  std::string username = receive_message(client_socket);
  if (username.empty()) {
    close_socket(client_socket);
    return; // Disconnected before sending username
  }

  // Remove newline char from username for clean formatting
  if (!username.empty() && username.back() == '\n') {
    username.pop_back();
  }

  // 2. Add client to thread-safe active list
  {
    std::lock_guard<std::mutex> lock(clients_mutex);
    clients.push_back({client_socket, username});
  }

  // 3. Broadcast join notification
  std::string join_msg = "[SERVER]: " + username + " has joined the chat.\n";
  broadcast_message(join_msg, client_socket);

  // 4. Continuously listen for messages
  while (true) {
    std::string msg = receive_message(client_socket);
    if (msg.empty()) {
      break; // Client disconnected
    }

    // Broadcast formatted message
    std::string formatted_msg = "[" + username + "]: " + msg;
    broadcast_message(formatted_msg, client_socket);
  }

  // 5. Cleanup on disconnect
  {
    std::lock_guard<std::mutex> lock(clients_mutex);
    clients.erase(std::remove_if(clients.begin(), clients.end(),
                                 [client_socket](const Client &c) {
                                   return c.socket == client_socket;
                                 }),
                  clients.end());
  }
  close_socket(client_socket);

  // Broadcast leave notification
  std::string leave_msg = "[SERVER]: " + username + " has left the chat.\n";
  broadcast_message(leave_msg, client_socket);
}

int main(int argc, char *argv[]) {
#ifdef _WIN32
  // Initialize Winsock on Windows
  WSADATA wsaData;
  if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
    std::cerr << "WSAStartup failed.\n";
    return 1;
  }
#endif

  int port = DEFAULT_PORT;
  if (argc > 1) {
    port = std::stoi(argv[1]);
  }

  // Creating socket (IPv4, TCP)
  int server_socket = socket(AF_INET, SOCK_STREAM, 0);
  if (server_socket == -1) {
    std::cerr << "Error creating server socket\n";
    return 1;
  }

  // Allow port reuse immediately after closing the server
#ifdef _WIN32
  char opt = 1;
#else
  int opt = 1;
#endif
  if (setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) <
      0) {
    std::cerr << "setsockopt failed\n";
    close_socket(server_socket);
    return 1;
  }

  // Address configuration
  sockaddr_in server_addr{};
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = INADDR_ANY; // Listen on all network interfaces
  server_addr.sin_port = htons(port);       // Convert to network byte order

  // Bind socket to the specified port
  if (bind(server_socket, (struct sockaddr *)&server_addr,
           sizeof(server_addr)) < 0) {
    std::cerr << "Bind failed on port " << port << "\n";
    close_socket(server_socket);
    return 1;
  }

  // Listen for incoming connections (allow up to 10 pending connections in
  // queue)
  if (listen(server_socket, 10) < 0) {
    std::cerr << "Listen failed\n";
    close_socket(server_socket);
    return 1;
  }

  std::cout << "Server listening on port " << port << "...\n";

  // Infinite loop to accept clients
  while (true) {
    sockaddr_in client_addr{};
    socklen_t client_len = sizeof(client_addr);
    int client_socket =
        accept(server_socket, (struct sockaddr *)&client_addr, &client_len);

    if (client_socket < 0) {
      std::cerr << "Accept failed\n";
      continue;
    }

    std::cout << "New client connected from " << inet_ntoa(client_addr.sin_addr)
              << "\n";

    // Spawn a new detached thread to handle the client
    std::thread client_thread(handle_client, client_socket);
    client_thread
        .detach(); // Detach to let the thread clean up its own resources
  }

  close_socket(server_socket);

#ifdef _WIN32
  WSACleanup();
#endif
  return 0;
}
