@echo off
pushd "%~dp0.."
echo Building SoundSpace (C++14 Manual DSA Engine + HTTP Server)...
g++ -std=c++14 -O2 -pthread -Wall -Wextra "cpp logic/src/main.cpp" "cpp logic/src/core/SoundSpaceEngine.cpp" "cpp logic/src/core/Persistence.cpp" "cpp logic/src/core/Benchmark.cpp" "cpp logic/src/server/HttpServer.cpp" -o soundspace.exe -lws2_32 -lwinhttp
if %ERRORLEVEL% NEQ 0 (
    echo Build FAILED!
    popd
    exit /b %ERRORLEVEL%
)
echo Build SUCCEEDED: soundspace.exe
echo Run soundspace.exe and open http://localhost:8080 in your browser.
popd
