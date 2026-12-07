#ifndef VERSIONFOREST_HASH_TABLE_H
#define VERSIONFOREST_HASH_TABLE_H

#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>

template <typename Key, typename Value, typename Hasher = std::hash<Key>>
class HashTable {
public:
    explicit HashTable(std::size_t bucketCount = 8)
        : bucketCount_(bucketCount == 0 ? 1 : bucketCount),
          buckets_(new Node*[bucketCount_]{}) {}

    ~HashTable() { clear(); }
    HashTable(const HashTable&) = delete;
    HashTable& operator=(const HashTable&) = delete;

    // Existing keys keep their original values.
    bool insert(Key key, Value value) {
        const std::size_t hash = hasher_(key);
        if (findNode(key, hash)) {
            return false;
        }
        if (size_ >= bucketCount_ - bucketCount_ / 4) {
            grow();
        }
        Node*& head = buckets_[hash % bucketCount_];
        head = new Node{std::move(key), std::move(value), hash, head};
        ++size_;
        return true;
    }

    Value* find(const Key& key) {
        Node* node = findNode(key, hasher_(key));
        return node ? &node->value : nullptr;
    }

    const Value* find(const Key& key) const {
        const Node* node = findNode(key, hasher_(key));
        return node ? &node->value : nullptr;
    }

    bool erase(const Key& key) {
        const std::size_t hash = hasher_(key);
        Node** link = &buckets_[hash % bucketCount_];
        while (*link) {
            Node* node = *link;
            if (node->hash == hash && node->key == key) {
                *link = node->next;
                delete node;
                --size_;
                return true;
            }
            link = &node->next;
        }
        return false;
    }

    std::size_t size() const noexcept { return size_; }
    std::size_t bucketCount() const noexcept { return bucketCount_; }

    void clear() noexcept {
        for (std::size_t index = 0; index < bucketCount_; ++index) {
            Node*& head = buckets_[index];
            while (head) {
                Node* node = head;
                head = node->next;
                delete node;
            }
        }
        size_ = 0;
    }

private:
    struct Node {
        Key key;
        Value value;
        std::size_t hash;
        Node* next;
    };

    Node* findNode(const Key& key, std::size_t hash) const {
        for (Node* node = buckets_[hash % bucketCount_]; node; node = node->next) {
            if (node->hash == hash && node->key == key) {
                return node;
            }
        }
        return nullptr;
    }

    void grow() {
        if (bucketCount_ > std::numeric_limits<std::size_t>::max() / 2) {
            throw std::length_error("Hash table capacity limit reached");
        }
        const std::size_t newCount = bucketCount_ * 2;
        std::unique_ptr<Node*[]> expanded(new Node*[newCount]{});
        for (std::size_t index = 0; index < bucketCount_; ++index) {
            Node* node = buckets_[index];
            while (node) {
                Node* next = node->next;
                Node*& head = expanded[node->hash % newCount];
                node->next = head;
                head = node;
                node = next;
            }
        }
        buckets_.swap(expanded);
        bucketCount_ = newCount;
    }

    std::size_t bucketCount_;
    std::unique_ptr<Node*[]> buckets_;
    std::size_t size_ = 0;
    Hasher hasher_{};
};

#endif
