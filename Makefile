CXX = g++
CXXFLAGS = -std=c++14 -O2 -pthread -Wall -Wextra
LDFLAGS = -lws2_32 -lwinhttp

CORE_SRCS = src/core/SoundSpaceEngine.cpp src/core/Persistence.cpp src/core/Benchmark.cpp
SERVER_SRCS = src/server/HttpServer.cpp src/main.cpp

all: soundspace.exe

soundspace.exe: $(CORE_SRCS) $(SERVER_SRCS)
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) $(SERVER_SRCS) -o soundspace.exe $(LDFLAGS)

test: tests/dsa_tests.cpp $(CORE_SRCS)
	$(CXX) $(CXXFLAGS) tests/dsa_tests.cpp $(CORE_SRCS) -o tests/dsa_tests.exe
	tests\dsa_tests.exe

clean:
	del /Q soundspace.exe tests\dsa_tests.exe 2>NUL || exit 0
