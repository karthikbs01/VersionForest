#include "FilenameTrie.h"

FilenameTrie::~FilenameTrie() {
    destroy(root_.firstChild);
}

FilenameTrie::Node*& FilenameTrie::childLink(Node& node, unsigned char character) {
    Node** link = &node.firstChild;
    while (*link && (*link)->character < character) {
        link = &(*link)->nextSibling;
    }
    return *link;
}

bool FilenameTrie::insert(std::string_view name, std::size_t id) {
    Node* node = &root_;
    for (unsigned char character : name) {
        Node*& link = childLink(*node, character);
        if (!link || link->character != character) {
            link = new Node{character, nullptr, link, {}};
        }
        node = link;
    }
    for (std::size_t index = 0; index < node->ids.size(); ++index) {
        if (node->ids[index] == id) {
            return false;
        }
    }
    node->ids.append(id);
    return true;
}

const FilenameTrie::Node* FilenameTrie::findNode(std::string_view name) const {
    const Node* node = &root_;
    for (unsigned char character : name) {
        node = node->firstChild;
        while (node && node->character < character) {
            node = node->nextSibling;
        }
        if (!node || node->character != character) {
            return nullptr;
        }
    }
    return node;
}

const DynamicArray<std::size_t>* FilenameTrie::find(std::string_view name) const {
    const Node* node = findNode(name);
    return node && node->ids.size() != 0 ? &node->ids : nullptr;
}

DynamicArray<std::size_t> FilenameTrie::findPrefix(std::string_view prefix) const {
    DynamicArray<std::size_t> ids;
    if (const Node* node = findNode(prefix)) {
        collect(*node, ids);
    }
    return ids;
}

bool FilenameTrie::erase(std::string_view name, std::size_t id) {
    return eraseFrom(root_, name, id);
}

bool FilenameTrie::eraseFrom(Node& node, std::string_view name, std::size_t id) {
    if (name.empty()) {
        for (std::size_t index = 0; index < node.ids.size(); ++index) {
            if (node.ids[index] == id) {
                for (std::size_t next = index + 1; next < node.ids.size(); ++next) {
                    node.ids[next - 1] = node.ids[next];
                }
                node.ids.popBack();
                return true;
            }
        }
        return false;
    }

    const auto character = static_cast<unsigned char>(name.front());
    Node*& link = childLink(node, character);
    if (!link || link->character != character || !eraseFrom(*link, name.substr(1), id)) {
        return false;
    }
    if (!link->firstChild && link->ids.size() == 0) {
        Node* removed = link;
        link = removed->nextSibling;
        delete removed;
    }
    return true;
}

void FilenameTrie::collect(const Node& node, DynamicArray<std::size_t>& ids) {
    for (std::size_t index = 0; index < node.ids.size(); ++index) {
        ids.append(node.ids[index]);
    }
    for (const Node* child = node.firstChild; child; child = child->nextSibling) {
        collect(*child, ids);
    }
}

void FilenameTrie::destroy(Node* first) {
    while (first) {
        Node* next = first->nextSibling;
        destroy(first->firstChild);
        delete first;
        first = next;
    }
}
