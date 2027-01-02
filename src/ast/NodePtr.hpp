#pragma once

/// @file NodePtr.hpp
/// @brief The pointer with which a node of the AST owns another one.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include <cstddef>
#include <memory>
#include <utility>

namespace cppi::ast {

/// Owns a node, or nothing. A copy of it has its own copy of the node: each instance of a template
/// with packs is bound from its own copy of the declaration.
template <class Node>
class NodePtr {
public:
    /// Nothing.
    NodePtr() noexcept = default;
    /// Nothing.
    NodePtr(std::nullptr_t) noexcept {}  // NOLINT(google-explicit-constructor): as in std::unique_ptr
    /// Takes `node`.
    NodePtr(std::unique_ptr<Node> node) noexcept  // NOLINT(google-explicit-constructor): a smart pointer too
        : node_(std::move(node)) {}
    NodePtr(const NodePtr& other) : node_(other.node_ ? std::make_unique<Node>(*other.node_) : nullptr) {}
    NodePtr(NodePtr&&) noexcept = default;
    NodePtr& operator=(const NodePtr& other) {
        if (this != &other) {
            NodePtr copy(other);  // `other` can be inside this node
            node_.swap(copy.node_);
        }
        return *this;
    }
    NodePtr& operator=(NodePtr&&) noexcept = default;
    ~NodePtr() = default;

    /// The node, or null.
    [[nodiscard]] Node* get() const noexcept { return node_.get(); }
    /// The node.
    [[nodiscard]] Node& operator*() const noexcept { return *node_; }
    /// A member of the node.
    [[nodiscard]] Node* operator->() const noexcept { return node_.get(); }
    /// Is there a node?
    [[nodiscard]] explicit operator bool() const noexcept { return node_ != nullptr; }
    /// Is there none?
    [[nodiscard]] friend bool operator==(const NodePtr& pointer, std::nullptr_t) noexcept {
        return pointer.node_ == nullptr;
    }

private:
    /// The node.
    std::unique_ptr<Node> node_;
};

}  // namespace cppi::ast
