@echo off
pushd "%~dp0.."
echo Building SoundSpace (C++14 Manual DSA Engine + HTTP Server)...
g++ -std=c++14 -O2 -pthread -Wall -Wextra src/main.cpp src/core/SoundSpaceEngine.cpp src/core/Persistence.cpp src/core/Benchmark.cpp src/server/HttpServer.cpp -o soundspace.exe -lws2_32 -lwinhttp
if %ERRORLEVEL% NEQ 0 (
    echo Build FAILED!
    popd
    exit /b %ERRORLEVEL%
)
echo Build SUCCEEDED: soundspace.exe
echo Run soundspace.exe and open http://localhost:8080 in your browser.
popd
