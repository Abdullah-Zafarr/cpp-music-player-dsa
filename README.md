# SoundSpace

SoundSpace is a Spotify-inspired music library and playback system built on a manual C++14 data structures and algorithms engine with a web UI.

## Screenshots

### Home
![SoundSpace Home](docs/screenshots/home.webp)

### Playlist and Queue
![SoundSpace Playlist and Queue](docs/screenshots/playlist.webp)

### Algorithm Benchmarks
![SoundSpace Algorithm Benchmarks](docs/screenshots/benchmarks.webp)

## Tech Stack

- **Core Engine:** C++14 with manual data structures (Dynamic Array, Doubly Linked List, Circular Linked List, Queue, Max-Heap Priority Queue, Stack, Binary Search Tree) and manual Merge Sort, Insertion Sort, Binary Search, and Linear Search.
- **HTTP Server & Networking:** Embedded C++ HTTP server built on Winsock2 (`ws2_32`) and WinHTTP (`winhttp`), with flat-file persistence in `data/`.
- **Frontend:** Vanilla HTML5, CSS3, and JavaScript (`frontend/public/`).
- **Optional Web Hosting:** Node.js serverless API mirror (`frontend/api/index.js`) for Vercel.

## Song Search and Playback APIs

- **YouTube Music Search (`/youtubei/v1/search`):** The backend proxies `/api/online/ytmusic` to `https://music.youtube.com/youtubei/v1/search` (via WinHTTP in C++ or `fetch` in Node.js) to fetch track metadata, album artwork, and video IDs.
- **YouTube IFrame Player API (`https://www.youtube.com/iframe_api`):** Streams full-length online tracks through a hidden `YT.Player` instance controlled by the custom player bar.
- **HTML5 `<audio>` API:** Plays bundled and user-uploaded local `.mp3`, `.wav`, `.ogg`, and `.m4a` files.
- **Simulated Timer Fallback:** Advances track progress in the UI when a song has no attached file or stream URL.

## Run Locally

Requires Windows and MinGW `g++` with C++14 support.

```bat
deployment\build.bat
soundspace.exe
```

Open `http://localhost:8080` in your browser. To run the unit tests:

```bat
mingw32-make test
```
