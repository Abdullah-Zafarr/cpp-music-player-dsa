CXX = g++
CXXFLAGS = -std=c++14 -O2 -pthread -Wall -Wextra
LDFLAGS = -lws2_32 -lwinhttp

CORE_SRCS = "cpp logic/src/core/SoundSpaceEngine.cpp" "cpp logic/src/core/Persistence.cpp" "cpp logic/src/core/Benchmark.cpp"
SERVER_SRCS = "cpp logic/src/server/HttpServer.cpp" "cpp logic/src/main.cpp"

all: soundspace.exe

soundspace.exe: $(CORE_SRCS) $(SERVER_SRCS)
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) $(SERVER_SRCS) -o soundspace.exe $(LDFLAGS)

test: "cpp logic/tests/dsa_tests.cpp" $(CORE_SRCS)
	$(CXX) $(CXXFLAGS) "cpp logic/tests/dsa_tests.cpp" $(CORE_SRCS) -o "cpp logic/tests/dsa_tests.exe"
	"cpp logic/tests/dsa_tests.exe"

clean:
	del /Q soundspace.exe "cpp logic\tests\dsa_tests.exe" 2>NUL || exit 0
