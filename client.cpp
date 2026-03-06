#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#define close_socket closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#define close_socket close
#endif

#define MAX_LENGTH 4096

// Function to safely send all data correctly handling partial writes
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

// Function to continuously read arriving broadcasts from the server
void receive_messages(int socket) {
  char buffer[MAX_LENGTH];
  while (true) {
    memset(buffer, 0, MAX_LENGTH);
    int bytes_received = recv(socket, buffer, MAX_LENGTH - 1, 0);
    if (bytes_received <= 0) {
      std::cout << "\n[Disconnected from server]\n";
      exit(0);
    }
    std::cout << buffer; // buffer is null-terminated due to memset
    std::cout.flush();
  }
}

int main(int argc, char *argv[]) {
  if (argc != 3) {
    std::cerr << "Usage: " << argv[0] << " <server_ip> <port>\n";
    return 1;
  }

#ifdef _WIN32
  // Initialize Winsock on Windows
  WSADATA wsaData;
  if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
    std::cerr << "WSAStartup failed.\n";
    return 1;
  }
#endif

  std::string ip = argv[1];
  int port = std::stoi(argv[2]);

  // Create Socket
  int client_socket = socket(AF_INET, SOCK_STREAM, 0);
  if (client_socket == -1) {
    std::cerr << "Error creating socket\n";
    return 1;
  }

  // Setup server address info
  sockaddr_in server_addr{};
  server_addr.sin_family = AF_INET;
  server_addr.sin_port = htons(port);
  if (inet_pton(AF_INET, ip.c_str(), &server_addr.sin_addr) <= 0) {
    std::cerr << "Invalid address / Address not supported\n";
    close_socket(client_socket);
    return 1;
  }

  // Connect to server
  if (connect(client_socket, (struct sockaddr *)&server_addr,
              sizeof(server_addr)) < 0) {
    std::cerr << "Connection failed\n";
    close_socket(client_socket);
    return 1;
  }

  std::cout << "Connected to chat server!\n";
  std::cout << "Enter username: ";
  std::string username;
  std::getline(std::cin, username);

  // Send the username first
  send_all(client_socket, username + "\n");

  // Spawn a detached thread to handle receiving messages
  std::thread recv_thread(receive_messages, client_socket);
  recv_thread.detach();

  // Main thread acts as user input loop for sending messages
  std::string message;
  while (true) {
    std::getline(std::cin, message);
    if (message == "/quit" || message == "/exit") {
      break;
    }
    if (!message.empty()) {
      send_all(client_socket, message + "\n");
    }
  }

  close_socket(client_socket);

#ifdef _WIN32
  WSACleanup();
#endif
  return 0;
}
