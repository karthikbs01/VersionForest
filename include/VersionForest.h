#ifndef VERSIONFOREST_VERSION_FOREST_H
#define VERSIONFOREST_VERSION_FOREST_H

#include "DynamicArray.h"
#include "HashTable.h"

struct VersionRelationship {
    double similarity = 0.0;
    bool contentOnly = false;
    bool equalTimestamps = false;
    bool explicitVersionOrder = false;
    bool conflictingVersionOrder = false;
    bool closeAlternative = false;
    bool shortContent = false;
    bool manual = false;

    bool uncertain() const noexcept {
        return contentOnly || equalTimestamps || conflictingVersionOrder || closeAlternative ||
               shortContent;
    }
};

class VersionNode {
public:
    std::size_t fileId() const noexcept { return fileId_; }
    const VersionNode* parent() const noexcept { return parent_; }
    const VersionNode* firstChild() const noexcept { return firstChild_; }
    const VersionNode* nextSibling() const noexcept { return nextSibling_; }
    const DynamicArray<std::size_t>& aliasIds() const noexcept { return aliasIds_; }
    const VersionRelationship& relationship() const noexcept { return relationship_; }
    bool isLeaf() const noexcept { return firstChild_ == nullptr; }
    bool isBranch() const noexcept { return firstChild_ != lastChild_; }

private:
    friend class VersionForest;

    VersionNode(std::size_t fileId, VersionRelationship relationship,
                DynamicArray<std::size_t> aliasIds)
        : fileId_(fileId), aliasIds_(std::move(aliasIds)), relationship_(relationship) {}

    std::size_t fileId_;
    DynamicArray<std::size_t> aliasIds_;
    VersionRelationship relationship_;
    VersionNode* parent_ = nullptr;
    VersionNode* firstChild_ = nullptr;
    VersionNode* lastChild_ = nullptr;
    VersionNode* nextSibling_ = nullptr;
};

class VersionForest {
public:
    bool addRoot(std::size_t fileId, DynamicArray<std::size_t> aliasIds = {});
    bool addChild(std::size_t parentId, std::size_t fileId, VersionRelationship relationship = {},
                  DynamicArray<std::size_t> aliasIds = {});
    const VersionNode* find(std::size_t fileId) const;
    const VersionNode* firstRoot() const noexcept { return firstRoot_; }
    std::size_t size() const noexcept { return nodes_.size(); }

    DynamicArray<const VersionNode*> depthFirst() const;
    DynamicArray<const VersionNode*> depthFirst(std::size_t fileId) const;
    DynamicArray<const VersionNode*> breadthFirst() const;
    // The terminal versions in the named node's subtree, one per branch.
    DynamicArray<const VersionNode*> latestVersions(std::size_t fileId) const;

    // Parent ID zero moves a node (and its subtree) to the roots.
    bool reparent(std::size_t fileId, std::size_t newParentId);
    // Only leaves can be removed. A removed node's aliases leave with the node.
    bool removeLeaf(std::size_t fileId);
    void clear() noexcept;

private:
    VersionNode* mutableNode(std::size_t fileId);
    bool addNode(VersionNode* parent, std::size_t fileId, VersionRelationship relationship,
                 DynamicArray<std::size_t> aliasIds);
    void attach(VersionNode& node, VersionNode* parent);
    void detach(VersionNode& node);

    // The index owns the nodes. Tree links refer to those nodes without owning them.
    HashTable<std::size_t, std::unique_ptr<VersionNode>> nodes_;
    VersionNode* firstRoot_ = nullptr;
    VersionNode* lastRoot_ = nullptr;
};

#endif
