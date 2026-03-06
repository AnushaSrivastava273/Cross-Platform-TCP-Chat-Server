# Multithreaded TCP Chat Server

A complete Multithreaded TCP Chat Server in C++ targeting Linux, using POSIX Sockets and Multithreading via `<thread>`.

## Components
* `server.cpp`: Main server program to accept multithreaded client connections and broadcast messages securely handling race conditions using `std::mutex`.
* `client.cpp`: Command-line chat client. Includes detached threads to receive real-time streams without interrupting UI input.
* `Makefile`: Standard GNU makefile to build binaries.

## How to Compile (Linux)

You can compile using `make` which internally utilizes `g++`:

```bash
make
```

Alternatively, to compile manually via terminal:
```bash
g++ -std=c++11 -Wall -pthread server.cpp -o server
g++ -std=c++11 -Wall -pthread client.cpp -o client
```

*Note: The `-pthread` flag is crucial as both the initial server processing and client broadcast reception require multithreading.*

## How to Run

1. **Start the Multi-Threaded Server:**
   Launch the server on your desired port. It listens by default on `8080`.
   ```bash
   ./server 8080
   ```

2. **Connect Clients:**
   Open a separate terminal window/tab per client. Point them to `127.0.0.1` and the server's port.
   ```bash
   ./client 127.0.0.1 8080
   ```
   * Repeat this command in multiple terminal windows to simulate multiple interacting clients. Any message typed in one client will reflect across the threads. Types `/quit` or `/exit` to gracefully leave the room limitlessly handling partial inputs.

## Socket Flow Explanations

### **Server Side**
1. **`socket()`**: Creates an endpoint for communication. Using `AF_INET` handles IPv4 and `SOCK_STREAM` configures TCP.
2. **`bind()`**: Assigns a local port number (e.g., `8080`) to the instantiated socket endpoint. This ensures the application acts as an intended destination locally for that respective port traffic.
3. **`listen()`**: Marks the socket as passive to start waiting for incoming connections. Configured with a `backlog` argument of `10`, representing maximum queued remote connections.
4. **`accept()`**: The server blocks continuously waiting. As a TCP request flows in, it spins off a **new dedicated client_socket** returning from `accept()`, delegating traffic to `std::thread(handle_client, client_socket)` to ensure the primary queue scales without interrupting current connections parsing.

### **Client Side**
1. **`socket()`**: Matches the `SOCK_STREAM` configuration.
2. **`connect()`**: Reaches out dynamically to establish an active TCP 3-way handshake over the bound IPv4 networking space to the destination's IP address.
