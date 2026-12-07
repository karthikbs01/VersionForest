#ifndef VERSIONFOREST_FILENAME_TRIE_H
#define VERSIONFOREST_FILENAME_TRIE_H

#include "DynamicArray.h"

#include <string_view>

class FilenameTrie {
public:
    FilenameTrie() = default;
    ~FilenameTrie();
    FilenameTrie(const FilenameTrie&) = delete;
    FilenameTrie& operator=(const FilenameTrie&) = delete;

    bool insert(std::string_view name, std::size_t id);
    const DynamicArray<std::size_t>* find(std::string_view name) const;
    // An ID indexed under several matching names can occur several times.
    DynamicArray<std::size_t> findPrefix(std::string_view prefix) const;
    bool erase(std::string_view name, std::size_t id);

private:
    struct Node {
        unsigned char character = 0;
        Node* firstChild = nullptr;
        Node* nextSibling = nullptr;
        DynamicArray<std::size_t> ids;
    };

    static Node*& childLink(Node& node, unsigned char character);
    const Node* findNode(std::string_view name) const;
    static bool eraseFrom(Node& node, std::string_view name, std::size_t id);
    static void collect(const Node& node, DynamicArray<std::size_t>& ids);
    static void destroy(Node* first);

    Node root_;
};

#endif
