#include "VersionForest.h"

namespace {

const VersionNode* nextInDepthFirstOrder(const VersionNode* node, const VersionNode* subtreeRoot) {
    if (node->firstChild()) {
        return node->firstChild();
    }
    while (node != subtreeRoot && !node->nextSibling()) {
        node = node->parent();
    }
    return node == subtreeRoot ? nullptr : node->nextSibling();
}

} // namespace

bool VersionForest::addRoot(std::size_t fileId, DynamicArray<std::size_t> aliasIds) {
    return addNode(nullptr, fileId, {}, std::move(aliasIds));
}

bool VersionForest::addChild(std::size_t parentId, std::size_t fileId,
                             VersionRelationship relationship, DynamicArray<std::size_t> aliasIds) {
    VersionNode* parent = mutableNode(parentId);
    return parent && addNode(parent, fileId, relationship, std::move(aliasIds));
}

bool VersionForest::addNode(VersionNode* parent, std::size_t fileId,
                            VersionRelationship relationship, DynamicArray<std::size_t> aliasIds) {
    if (fileId == 0 || nodes_.find(fileId)) {
        return false;
    }
    std::unique_ptr<VersionNode> node(new VersionNode(fileId, relationship, std::move(aliasIds)));
    VersionNode* link = node.get();
    nodes_.insert(fileId, std::move(node));
    attach(*link, parent);
    return true;
}

void VersionForest::attach(VersionNode& node, VersionNode* parent) {
    VersionNode*& first = parent ? parent->firstChild_ : firstRoot_;
    VersionNode*& last = parent ? parent->lastChild_ : lastRoot_;
    node.parent_ = parent;
    if (last) {
        last->nextSibling_ = &node;
    } else {
        first = &node;
    }
    last = &node;
}

void VersionForest::detach(VersionNode& node) {
    VersionNode* parent = node.parent_;
    VersionNode*& first = parent ? parent->firstChild_ : firstRoot_;
    VersionNode*& last = parent ? parent->lastChild_ : lastRoot_;
    VersionNode* previous = nullptr;
    if (first == &node) {
        first = node.nextSibling_;
    } else {
        previous = first;
        while (previous->nextSibling_ != &node) {
            previous = previous->nextSibling_;
        }
        previous->nextSibling_ = node.nextSibling_;
    }
    if (last == &node) {
        last = previous;
    }
    node.parent_ = nullptr;
    node.nextSibling_ = nullptr;
}

const VersionNode* VersionForest::find(std::size_t fileId) const {
    const auto* node = nodes_.find(fileId);
    return node ? node->get() : nullptr;
}

VersionNode* VersionForest::mutableNode(std::size_t fileId) {
    auto* node = nodes_.find(fileId);
    return node ? node->get() : nullptr;
}

DynamicArray<const VersionNode*> VersionForest::depthFirst() const {
    DynamicArray<const VersionNode*> order;
    for (auto* node = firstRoot(); node; node = nextInDepthFirstOrder(node, nullptr)) {
        order.append(node);
    }
    return order;
}

DynamicArray<const VersionNode*> VersionForest::depthFirst(std::size_t fileId) const {
    DynamicArray<const VersionNode*> order;
    const auto* root = find(fileId);
    for (auto* node = root; node; node = nextInDepthFirstOrder(node, root)) {
        order.append(node);
    }
    return order;
}

DynamicArray<const VersionNode*> VersionForest::breadthFirst() const {
    DynamicArray<const VersionNode*> order;
    for (auto* root = firstRoot(); root; root = root->nextSibling()) {
        order.append(root);
    }
    // The output array also serves as a queue. Read each item once from the front.
    for (std::size_t index = 0; index < order.size(); ++index) {
        for (auto* child = order[index]->firstChild(); child; child = child->nextSibling()) {
            order.append(child);
        }
    }
    return order;
}

DynamicArray<const VersionNode*> VersionForest::latestVersions(std::size_t fileId) const {
    DynamicArray<const VersionNode*> leaves;
    const VersionNode* root = find(fileId);
    for (auto* node = root; node; node = nextInDepthFirstOrder(node, root)) {
        if (node->isLeaf()) {
            leaves.append(node);
        }
    }
    return leaves;
}

bool VersionForest::reparent(std::size_t fileId, std::size_t newParentId) {
    VersionNode* node = mutableNode(fileId);
    VersionNode* parent = mutableNode(newParentId);
    if (!node || (newParentId != 0 && !parent)) {
        return false;
    }
    for (auto* ancestor = parent; ancestor; ancestor = ancestor->parent_) {
        if (ancestor == node) {
            return false;
        }
    }
    if (node->parent_ != parent) {
        detach(*node);
        attach(*node, parent);
        node->relationship_ = {};
        node->relationship_.manual = true;
    }
    return true;
}

bool VersionForest::removeLeaf(std::size_t fileId) {
    VersionNode* node = mutableNode(fileId);
    if (!node || !node->isLeaf()) {
        return false;
    }
    detach(*node);
    return nodes_.erase(fileId);
}

void VersionForest::clear() noexcept {
    firstRoot_ = nullptr;
    lastRoot_ = nullptr;
    nodes_.clear();
}
