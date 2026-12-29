#ifndef SOUNDSPACE_BINARY_SEARCH_TREE_H
#define SOUNDSPACE_BINARY_SEARCH_TREE_H

#include "DynamicArray.h"
#include <cctype>
#include <string>

namespace dsa {

class BinarySearchTree {
public:
    struct Node {
        std::string keyLower;   // Normalized lowercase title for ordering
        std::string title;      // Original title
        int songId;
        Node* left;
        Node* right;

        Node(const std::string& lower, const std::string& origTitle, int id)
            : keyLower(lower), title(origTitle), songId(id), left(nullptr), right(nullptr) {}
    };

    struct VisualNode {
        int songId;
        std::string title;
        int leftSongId;   // -1 if null
        int rightSongId;  // -1 if null
        int depth;
    };

private:
    Node* root_;
    int size_;

    static std::string toLower(const std::string& s) {
        std::string res = s;
        for (size_t i = 0; i < res.size(); ++i) {
            res[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(res[i])));
        }
        return res;
    }

    static int compareKeys(const std::string& keyA, int idA, const std::string& keyB, int idB) {
        if (keyA < keyB) return -1;
        if (keyA > keyB) return 1;
        if (idA < idB) return -1;
        if (idA > idB) return 1;
        return 0;
    }

    Node* insertRec(Node* node, const std::string& keyLower, const std::string& title, int songId, bool& inserted) {
        if (!node) {
            inserted = true;
            return new Node(keyLower, title, songId);
        }
        int cmp = compareKeys(keyLower, songId, node->keyLower, node->songId);
        if (cmp < 0) {
            node->left = insertRec(node->left, keyLower, title, songId, inserted);
        } else if (cmp > 0) {
            node->right = insertRec(node->right, keyLower, title, songId, inserted);
        }
        return node;
    }

    Node* findMin(Node* node) const {
        while (node && node->left) {
            node = node->left;
        }
        return node;
    }

    Node* removeRec(Node* node, const std::string& keyLower, int songId, bool& removed) {
        if (!node) return nullptr;

        int cmp = compareKeys(keyLower, songId, node->keyLower, node->songId);
        if (cmp < 0) {
            node->left = removeRec(node->left, keyLower, songId, removed);
        } else if (cmp > 0) {
            node->right = removeRec(node->right, keyLower, songId, removed);
        } else {
            removed = true;
            if (!node->left && !node->right) {
                delete node;
                return nullptr;
            } else if (!node->left) {
                Node* rightChild = node->right;
                delete node;
                return rightChild;
            } else if (!node->right) {
                Node* leftChild = node->left;
                delete node;
                return leftChild;
            } else {
                Node* successor = findMin(node->right);
                node->keyLower = successor->keyLower;
                node->title = successor->title;
                node->songId = successor->songId;
                bool dummy = false;
                node->right = removeRec(node->right, successor->keyLower, successor->songId, dummy);
            }
        }
        return node;
    }

    void inOrderRec(Node* node, DynamicArray<int>& out) const {
        if (!node) return;
        inOrderRec(node->left, out);
        out.pushBack(node->songId);
        inOrderRec(node->right, out);
    }

    void searchExactRec(Node* node, const std::string& targetLower, DynamicArray<int>& out, long long& comparisons) const {
        if (!node) return;
        ++comparisons;
        if (targetLower < node->keyLower) {
            searchExactRec(node->left, targetLower, out, comparisons);
        } else if (targetLower > node->keyLower) {
            searchExactRec(node->right, targetLower, out, comparisons);
        } else {
            // Exact title match found; also inspect both subtrees for duplicate titles with different IDs
            searchExactRec(node->left, targetLower, out, comparisons);
            out.pushBack(node->songId);
            searchExactRec(node->right, targetLower, out, comparisons);
        }
    }

    int heightRec(Node* node) const {
        if (!node) return 0;
        int lh = heightRec(node->left);
        int rh = heightRec(node->right);
        return 1 + (lh > rh ? lh : rh);
    }

    void destroyRec(Node* node) {
        if (!node) return;
        destroyRec(node->left);
        destroyRec(node->right);
        delete node;
    }

    void exportRec(Node* node, int depth, DynamicArray<VisualNode>& out, int maxNodes) const {
        if (!node || out.size() >= maxNodes) return;
        VisualNode vn;
        vn.songId = node->songId;
        vn.title = node->title;
        vn.leftSongId = node->left ? node->left->songId : -1;
        vn.rightSongId = node->right ? node->right->songId : -1;
        vn.depth = depth;
        out.pushBack(vn);
        exportRec(node->left, depth + 1, out, maxNodes);
        exportRec(node->right, depth + 1, out, maxNodes);
    }

public:
    BinarySearchTree() : root_(nullptr), size_(0) {}

    ~BinarySearchTree() {
        clear();
    }

    // Prevent shallow pointer copying
    BinarySearchTree(const BinarySearchTree&) = delete;
    BinarySearchTree& operator=(const BinarySearchTree&) = delete;

    void insert(const std::string& title, int songId) {
        bool inserted = false;
        root_ = insertRec(root_, toLower(title), title, songId, inserted);
        if (inserted) ++size_;
    }

    bool remove(const std::string& title, int songId) {
        bool removed = false;
        root_ = removeRec(root_, toLower(title), songId, removed);
        if (removed) --size_;
        return removed;
    }

    DynamicArray<int> searchExact(const std::string& title, long long& comparisons) const {
        comparisons = 0;
        DynamicArray<int> results;
        searchExactRec(root_, toLower(title), results, comparisons);
        return results;
    }

    DynamicArray<int> inOrderTraversal() const {
        DynamicArray<int> out(size_);
        inOrderRec(root_, out);
        return out;
    }

    DynamicArray<VisualNode> exportVisualNodes(int maxNodes = 63) const {
        DynamicArray<VisualNode> out;
        exportRec(root_, 0, out, maxNodes);
        return out;
    }

    int rootSongId() const { return root_ ? root_->songId : -1; }
    int height() const { return heightRec(root_); }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

    void clear() {
        destroyRec(root_);
        root_ = nullptr;
        size_ = 0;
    }
};

} // namespace dsa

#endif // SOUNDSPACE_BINARY_SEARCH_TREE_H
