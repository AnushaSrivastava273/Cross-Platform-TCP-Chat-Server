CXX = g++
CXXFLAGS = -std=c++11 -Wall -pthread

# Auto-detect OS to link Winsock appropriately on Windows
ifeq ($(OS),Windows_NT)
    LIBS = -lws2_32
    EXT = .exe
else
    LIBS = 
    EXT =
endif

all: server client

server: server.cpp
	$(CXX) $(CXXFLAGS) server.cpp -o server$(EXT) $(LIBS)

client: client.cpp
	$(CXX) $(CXXFLAGS) client.cpp -o client$(EXT) $(LIBS)

clean:
	rm -f server$(EXT) client$(EXT)
