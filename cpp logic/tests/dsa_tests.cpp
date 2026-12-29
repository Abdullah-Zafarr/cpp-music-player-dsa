#include "../src/core/Benchmark.h"
#include "../src/core/Persistence.h"
#include "../src/core/SoundSpaceEngine.h"
#include <cassert>
#include <iostream>
#include <string>

static void testDynamicArray() {
    dsa::DynamicArray<int> arr;
    assert(arr.empty());
    for (int i = 0; i < 20; ++i) arr.pushBack(i * 10);
    assert(arr.size() == 20);
    arr.insertAt(0, -1);
    assert(arr[0] == -1 && arr.size() == 21);
    arr.removeAt(0);
    assert(arr[0] == 0 && arr.size() == 20);
    arr.swapElements(0, 19);
    assert(arr[0] == 190 && arr[19] == 0);
    std::cout << "[PASS] DynamicArray\n";
}

static void testDoublyLinkedList() {
    dsa::DoublyLinkedList<int> list;
    list.pushBack(10);
    list.pushBack(20);
    list.pushBack(30);
    list.pushFront(5);
    assert(list.size() == 4);
    assert(list.getAt(0) == 5 && list.getAt(3) == 30);

    list.insertAt(2, 15);
    assert(list.getAt(2) == 15 && list.size() == 5);

    assert(list.move(4, 0)); // Move 30 from end to front
    assert(list.getAt(0) == 30 && list.getAt(1) == 5);

    assert(list.move(0, 4)); // Move 30 back to end
    assert(list.getAt(4) == 30);

    assert(list.hasNext(1) && list.getNext(1) == 15);
    assert(list.hasPrev(1) && list.getPrev(1) == 5);

    int removed = list.removeAt(2);
    assert(removed == 15 && list.size() == 4);
    std::cout << "[PASS] DoublyLinkedList\n";
}

static void testCircularLinkedList() {
    dsa::CircularLinkedList<int> ring;
    ring.append(1);
    ring.append(2);
    ring.append(3);
    assert(ring.isCircularValid());
    assert(ring.current() == 1);
    assert(ring.advance() == 2);
    assert(ring.advance() == 3);
    assert(ring.advance() == 1); // Last wraps to first!
    assert(ring.removeFirst(2));
    assert(ring.size() == 2 && ring.isCircularValid());
    std::cout << "[PASS] CircularLinkedList\n";
}

static void testQueueAndPriorityQueue() {
    dsa::Queue<int> q;
    q.enqueue(101);
    q.enqueue(102);
    q.enqueue(103);
    assert(q.peek() == 101);
    assert(q.reorder(2, 0)); // 103, 101, 102
    assert(q.dequeue() == 103);
    assert(q.dequeue() == 101);
    assert(q.dequeue() == 102);
    assert(q.empty());

    dsa::PriorityQueue<int> pq;
    pq.push(1, 2);
    pq.push(2, 5);
    pq.push(3, 5); // Same priority 5 -> FIFO tie-breaker (2 before 3)
    pq.push(4, 3);
    assert(pq.pop().value == 2);
    assert(pq.pop().value == 3);
    assert(pq.pop().value == 4);
    assert(pq.pop().value == 1);
    assert(pq.empty());
    std::cout << "[PASS] Queue & PriorityQueue (Max-Heap)\n";
}

static void testStack() {
    dsa::Stack<int> st(3);
    st.push(10);
    st.push(20);
    st.push(30);
    st.push(40); // Capacity 3 trims bottom (10)
    assert(st.size() == 3);
    assert(st.pop() == 40);
    assert(st.pop() == 30);
    assert(st.pop() == 20);
    assert(st.empty());
    std::cout << "[PASS] Stack\n";
}

static void testBinarySearchTree() {
    dsa::BinarySearchTree bst;
    bst.insert("Zebra", 1);
    bst.insert("Alpha", 2);
    bst.insert("Midnight", 3);
    bst.insert("Alpha", 4); // Duplicate title with different ID
    assert(bst.size() == 4);

    dsa::DynamicArray<int> ordered = bst.inOrderTraversal();
    assert(ordered.size() == 4);
    assert(ordered[0] == 2 && ordered[1] == 4 && ordered[2] == 3 && ordered[3] == 1);

    long long comps = 0;
    dsa::DynamicArray<int> found = bst.searchExact("alpha", comps);
    assert(found.size() == 2 && comps > 0);

    assert(bst.remove("Alpha", 2));
    assert(bst.size() == 3);
    std::cout << "[PASS] BinarySearchTree\n";
}

static void testSortingAndSearching() {
    dsa::DynamicArray<core::Song> songs;
    songs.pushBack(core::Song(1, "Delta", "Artist C", "Album Z", "Rock", 200));
    songs.pushBack(core::Song(2, "Alpha", "Artist A", "Album M", "Pop", 180));
    songs.pushBack(core::Song(3, "Charlie", "Artist B", "Album A", "Jazz", 210));
    songs.pushBack(core::Song(4, "Bravo", "Artist A", "Album B", "Pop", 190));

    dsa::DynamicArray<core::Song> mCopy = songs;
    dsa::SortStats ms = dsa::mergeSort(mCopy, core::SongFieldComparator("title", true));
    assert(mCopy[0].title == "Alpha" && mCopy[1].title == "Bravo" && mCopy[2].title == "Charlie" && mCopy[3].title == "Delta");
    assert(ms.comparisons > 0);

    dsa::DynamicArray<core::Song> iCopy = songs;
    dsa::SortStats is = dsa::insertionSort(iCopy, core::SongFieldComparator("title", true));
    assert(iCopy[0].title == "Alpha" && iCopy[3].title == "Delta");
    assert(is.comparisons > 0);

    dsa::SearchStats bs = dsa::binarySearchExact(mCopy, "charlie", [](const core::Song& s) {
        return s.fieldLower("title");
    });
    assert(bs.matchedIndices.size() == 1 && mCopy[bs.matchedIndices[0]].id == 3);

    dsa::SearchStats ls = dsa::linearSearchPartial(songs, [](const core::Song& s) {
        return s.fieldLower("artist").find("artist a") != std::string::npos;
    });
    assert(ls.matchedIndices.size() == 2);
    std::cout << "[PASS] MergeSort, InsertionSort, BinarySearch & LinearSearch\n";
}

static void testEnginePlaybackUndoAndPersistence() {
    std::string testDir = "data_test_tmp";
    core::SoundSpaceEngine engine(testDir);
    engine.seedDefaultLibrary();

    assert(engine.getLibrary().size() == 57);
    assert(engine.getPlaylists().size() == 5);
    assert(engine.regularQueue().empty());
    assert(engine.priorityQueue().empty());
    const dsa::DynamicArray<core::Song>& seededLib = engine.getLibrary();
    for (int i = 0; i < seededLib.size(); ++i) {
        assert(!seededLib[i].liked);
    }

    // Clear seeded queues for deterministic playback assertions
    engine.clearPriorityQueue();
    engine.clearRegularQueue();

    engine.playSong(1, -1);
    engine.enqueueRegular(4);
    engine.enqueuePriority(5, 5);
    engine.enqueuePriority(6, 2);

    // Next must pull P5 (id 5) -> P2 (id 6) -> Regular (id 4)
    assert(engine.nextTrack() && engine.currentSongId() == 5 && engine.lastPlaybackSource() == "priority_queue");
    assert(engine.nextTrack() && engine.currentSongId() == 6 && engine.lastPlaybackSource() == "priority_queue");
    assert(engine.nextTrack() && engine.currentSongId() == 4 && engine.lastPlaybackSource() == "regular_queue");

    // Previous pops History Stack: 6 -> 5 -> 1
    assert(engine.previousTrack() && engine.currentSongId() == 6 && engine.lastPlaybackSource() == "history_stack");
    assert(engine.previousTrack() && engine.currentSongId() == 5);
    assert(engine.previousTrack() && engine.currentSongId() == 1);

    // Undo playlist edit
    int plId = engine.getPlaylists()[0].id();
    int beforeCount = engine.getPlaylistById(plId)->size();
    assert(engine.addSongToPlaylist(plId, 18));
    assert(engine.getPlaylistById(plId)->size() == beforeCount + 1);
    std::string undone;
    assert(engine.undoLastEdit(undone));
    assert(engine.getPlaylistById(plId)->size() == beforeCount);

    // Persistence round-trip
    engine.enqueueRegular(7, false);
    engine.enqueuePriority(8, 4, false);
    assert(engine.saveToDisk());

    core::SoundSpaceEngine reloaded(testDir);
    assert(reloaded.loadFromDisk());
    assert(reloaded.getLibrary().size() == 57);
    assert(reloaded.getPlaylists().size() == 5);
    assert(reloaded.regularQueue().size() == 1 && reloaded.regularQueue().peek() == 7);
    assert(reloaded.priorityQueue().size() == 1 && reloaded.priorityQueue().top().value == 8);
    std::cout << "[PASS] Engine Playback, Undo Stack & File Persistence\n";
}

static void testBenchmarks() {
    dsa::DynamicArray<int> sizes;
    sizes.pushBack(100);
    sizes.pushBack(300);
    dsa::DynamicArray<core::BenchmarkPoint> pts = core::BenchmarkRunner::runSuite(sizes, "title");
    assert(pts.size() == 2);
    assert(pts[1].insertionSortComparisons > pts[1].mergeSortComparisons);
    assert(pts[1].linearSearchComparisons > pts[1].binarySearchComparisons);
    std::string csv = core::BenchmarkRunner::toCsv(pts);
    assert(csv.find("MergeSort_us") != std::string::npos);
    std::cout << "[PASS] BenchmarkRunner (Merge vs Insertion, Binary vs Linear vs BST)\n";
}

int main() {
    testDynamicArray();
    testDoublyLinkedList();
    testCircularLinkedList();
    testQueueAndPriorityQueue();
    testStack();
    testBinarySearchTree();
    testSortingAndSearching();
    testEnginePlaybackUndoAndPersistence();
    testBenchmarks();
    std::cout << "\nALL DSA & CORE TESTS PASSED SUCCESSFULLY!\n";
    return 0;
}
