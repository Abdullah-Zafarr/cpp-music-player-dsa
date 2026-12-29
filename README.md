# SoundSpace

SoundSpace is a Spotify-inspired music library and playback system built on a manual C++14 data structures and algorithms engine. It pairs an embedded Winsock/WinHTTP server and a three-panel web UI with an optional Vercel serverless adapter (`frontend/api/index.js`).

## Screenshots

### Home View
The three-panel workspace displays the library sidebar, featured playlists, the active Now Playing panel, and the bottom playback bar.

![SoundSpace Home View](docs/screenshots/home.png)

### Playlist and Queue View
Playlists are backed by a custom Doubly Linked List with track reordering, while the right panel tracks the Priority Max-Heap and FIFO regular queue.

![SoundSpace Playlist and Queue View](docs/screenshots/playlist.png)

### Live C++ DSA Inspector
The inspector renders real-time snapshots of the underlying C++ data structures, including the Doubly Linked List playlist and the Circular Linked List Repeat-All ring.

![SoundSpace Live DSA Inspector](docs/screenshots/dsa-inspector.png)

### Algorithm Benchmarks Lab
The benchmark runner times Merge Sort, Insertion Sort, Binary Search, BST Search, and Linear Search in C++ using Windows `QueryPerformanceCounter`.

![SoundSpace Algorithm Benchmarks Lab](docs/screenshots/benchmarks.png)

## Data Structures and Algorithms

Every core structure in `cpp logic/src/dsa/` is implemented manually without STL containers.

| Module | File | Role | Time Complexity |
| --- | --- | --- | --- |
| `DynamicArray<T>` | `cpp logic/src/dsa/DynamicArray.h` | Song library storage and shuffle order | `O(1)` amortized append, `O(1)` index access |
| `DoublyLinkedList<T>` | `cpp logic/src/dsa/DoublyLinkedList.h` | Playlist track sequences with bidirectional traversal and reordering | `O(1)` head/tail, `O(n)` indexed insert/move |
| `CircularLinkedList<T>` | `cpp logic/src/dsa/CircularLinkedList.h` | Repeat-All playback ring (`tail->next == head`) | `O(1)` advance with wrap-around |
| `Queue<T>` | `cpp logic/src/dsa/Queue.h` | FIFO regular Up-Next playback queue | `O(1)` enqueue/dequeue |
| `PriorityQueue<T>` | `cpp logic/src/dsa/PriorityQueue.h` | Max-Heap priority queue with sequence-number FIFO tie-breaking | `O(log n)` push/pop |
| `Stack<T>` | `cpp logic/src/dsa/Stack.h` | Playback history stack and bounded edit Undo stack | `O(1)` push/pop |
| `BinarySearchTree` | `cpp logic/src/dsa/BinarySearchTree.h` | Case-insensitive title index for exact lookup and sorted in-order traversal | `O(h)` (`O(log n)` average) |
| Sorting | `cpp logic/src/dsa/SortingAlgorithms.h` | Merge Sort and Insertion Sort by title, artist, album, genre, or duration | Merge `O(n log n)`, Insertion `O(n^2)` |
| Searching | `cpp logic/src/dsa/SearchingAlgorithms.h` | Exact Binary Search on sorted data and partial substring Linear Search | Binary `O(log n)`, Linear `O(n)` |

## Core Features

- **Playback priority resolution:** Next-track selection checks the Priority Max-Heap first, then the FIFO regular queue, then the active playlist, full library, or Repeat-All circular ring.
- **Audio playback modes:** Plays uploaded local `.mp3`/`.wav`/`.ogg`/`.m4a` files, streams full-length tracks through YouTube Music integration, and falls back to a simulated timer when no audio source is attached.
- **Undo stack:** Reverts playlist and queue edits in LIFO order.
- **Flat-file persistence:** Saves and reloads library records, playlists, queues, and playback state from `data/library.txt`, `data/playlists.txt`, and `data/queue.txt`.
- **Live DSA Inspector:** Exposes internal nodes, heap state, stacks, queues, and BST structure through `/api/dsa/inspect`.
- **Benchmark suite:** Compares sorting and searching runtimes and comparison counts across increasing library sizes, with CSV export.

## Project Structure

```text
.
├── cpp logic/
│   ├── src/
│   │   ├── core/                # Engine, Song, Playlist, EditAction, Persistence, Benchmark
│   │   ├── dsa/                 # Nine manual C++14 DSA headers
│   │   ├── server/              # Embedded Winsock/WinHTTP server and JSON helpers
│   │   └── main.cpp             # Server entry point (default port 8080)
│   └── tests/
│       └── dsa_tests.cpp        # Unit tests for DSA modules, engine, persistence, benchmarks
├── data/
│   ├── audio/                   # Local MP3 assets
│   ├── library.txt              # Persisted song catalog
│   ├── playlists.txt            # Persisted playlist definitions
│   └── queue.txt                # Persisted queues and playback state
├── deployment/
│   ├── .vercelignore            # Files excluded from Vercel deployments
│   ├── build.bat                # Windows MinGW build script
│   └── vercel.json              # Vercel routing configuration
├── docs/
│   └── screenshots/             # UI screenshots for this README
├── frontend/
│   ├── api/
│   │   └── index.js             # Vercel serverless API adapter
│   └── public/                  # Static HTML/CSS/JS UI, audio, and WebP covers
├── Makefile                     # GNU Make build and test targets
├── Proposal.pdf                 # Project proposal
├── README.md                    # Project documentation
└── SoundSpace_DSA_Presentation.pptx
```

## Build and Run Locally

Requires Windows and MinGW `g++` with C++14 support (`-lws2_32 -lwinhttp`).

### Using `deployment/build.bat`

```bat
deployment\build.bat
soundspace.exe
```

### Using `Makefile`

```bat
mingw32-make
soundspace.exe
```

### Direct `g++` command

```bat
g++ -std=c++14 -O2 -pthread -Wall -Wextra "cpp logic/src/main.cpp" "cpp logic/src/core/SoundSpaceEngine.cpp" "cpp logic/src/core/Persistence.cpp" "cpp logic/src/core/Benchmark.cpp" "cpp logic/src/server/HttpServer.cpp" -o soundspace.exe -lws2_32 -lwinhttp
soundspace.exe 8080
```

Open `http://localhost:8080` in a browser. Pass an optional port argument (`soundspace.exe <port>`) to bind a different port.

### Vercel Deployment (Optional)

Optional Vercel hosting uses `deployment/vercel.json`, `deployment/.vercelignore`, `frontend/api/index.js`, and `frontend/public/`. Place `vercel.json` and `.vercelignore` in `frontend/` and set Vercel's Root Directory to `frontend` to deploy. Local desktop execution uses `soundspace.exe`.

## Running Unit Tests

Build and run `cpp logic/tests/dsa_tests.cpp`, which covers `DynamicArray`, `DoublyLinkedList`, `CircularLinkedList`, `Queue`, `PriorityQueue`, `Stack`, `BinarySearchTree`, sorting and searching algorithms, playback/undo/persistence round-trips, and `BenchmarkRunner`:

```bat
mingw32-make test
```

Or compile and run directly:

```bat
g++ -std=c++14 -O2 -pthread -Wall -Wextra "cpp logic/tests/dsa_tests.cpp" "cpp logic/src/core/SoundSpaceEngine.cpp" "cpp logic/src/core/Persistence.cpp" "cpp logic/src/core/Benchmark.cpp" -o "cpp logic/tests/dsa_tests.exe"
"cpp logic\tests\dsa_tests.exe"
```

## HTTP API Endpoints

| Endpoint | Method | Purpose |
| --- | --- | --- |
| `/api/state` | `GET` | Return library, playlists, queues, and playback state |
| `/api/dsa/inspect` | `GET` | Return live snapshot of the internal data structures |
| `/api/benchmarks` | `GET` | Run sorting and searching benchmarks and return JSON/CSV |
| `/api/songs` | `POST` | Add a song to the library |
| `/api/songs/*` | `GET` / `PUT` / `DELETE` / `POST` | Manage, update, like, or remove individual songs |
| `/api/upload-audio` | `POST` | Upload local audio files |
| `/api/library/sort` | `GET` | Sort library via Merge Sort or Insertion Sort |
| `/api/library/search` | `GET` | Search library via Binary Search, BST, or Linear Search |
| `/api/online/ytmusic` | `GET` | Query online YouTube Music tracks |
| `/api/playlists` | `POST` | Create a playlist |
| `/api/playlists/*` | `PUT` / `DELETE` / `POST` | Rename, delete, add, remove, or reorder playlist tracks |
| `/api/queue/regular` | `POST` | Enqueue a track into the FIFO queue |
| `/api/queue/regular/reorder` | `POST` | Reorder regular queue items |
| `/api/queue/regular/clear` | `POST` | Clear the regular queue |
| `/api/queue/regular/*` | `DELETE` | Remove an item from the regular queue |
| `/api/queue/priority` | `POST` | Push a track into the Priority Max-Heap |
| `/api/queue/priority/clear` | `POST` | Clear the priority queue |
| `/api/queue/priority/*` | `DELETE` | Remove an item from the priority queue |
| `/api/undo` | `POST` | Undo the last playlist or queue edit |
| `/api/playback/play` | `POST` | Play a track or playlist |
| `/api/playback/toggle` | `POST` | Toggle play/pause |
| `/api/playback/next` | `POST` | Advance to the next track |
| `/api/playback/prev` | `POST` | Return to the previous track from history |
| `/api/playback/shuffle` | `POST` | Toggle shuffle order |
| `/api/playback/repeat` | `POST` | Cycle repeat mode (`OFF`, `ALL`, `ONE`) |
| `/api/persistence/save` | `POST` | Save current state to `data/` |
| `/api/persistence/reload` | `POST` | Reload state from `data/` |
| `/api/persistence/reset` | `POST` | Reset the demo library |

## Credits

DSA Lab — Semester III, Department of Computer Science, NASTP Institute of Information Technology.

- **Instructor:** Sir Daniyal Qadri
- **Team:** Abdullah Zafar (014), Abdullah Iftikhar (012), Nouman Arshad (006), Soban Ejaz (008)
