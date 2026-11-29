// src/memory/memory_index.cpp — YOU IMPLEMENT. Spec §4.3.

#include "memory/memory_index.h"
#include <algorithm>
#include <utility>

MemoryIndex::~MemoryIndex() {
    destruct(root_);
}

bool MemoryIndex::insert(MemoryRecord rec) {
    if (find(rec.id) != nullptr) {
        return false;
    }

    Node* node = new Node{std::move(rec)};

    if(root_ == nullptr) {
        root_ = node;
        count_++;
        return true;
    }

    Node* temp = root_;
    while(temp != nullptr){
        if (node->rec.id == temp->rec.id){
            delete node;
            return false;
        }

        if(node->rec.id < temp->rec.id){
            if (temp->left == nullptr) {
                temp->left = node;
                break;
            }
            temp = temp->left;
        } else {
            if(temp->right == nullptr){
                temp->right = node;
                break;
            }
            temp = temp->right;
        }
    }

    count_++;
    return true;

}

const MemoryRecord* MemoryIndex::find(std::uint64_t id) const {
    if(root_ == nullptr){
        return nullptr;
    }

    Node* node = root_;

    while(node != nullptr){
        if(node->rec.id == id){
            return &node->rec;
        } else if(id < node->rec.id){
            node = node->left;
        } else {
            node = node->right;
        }
    }

    return nullptr;
}

bool MemoryIndex::remove(std::uint64_t id) {
    if(root_ == nullptr){
        return false;
    }

    Node* node = root_;
    Node* parent = nullptr;

    while(node != nullptr){
        if(node->rec.id == id){
            if(!case1(parent, node)){
                if(!case2(parent, node)){
                    case3(parent, node);
                }
            }

            node->left = nullptr;
            node->right = nullptr;
            delete node;
            node = nullptr;
            count_--;
            return true;
        } else if(id < node->rec.id){
            parent = node;
            node = node->left;
        } else{
            parent = node;
            node = node->right;
        }
    }

    return false;
}

std::size_t MemoryIndex::size() const noexcept { return count_; }

std::size_t MemoryIndex::height() const {
    if(root_ == nullptr) {
        return 0;
    }

    return height(root_);
}

void MemoryIndex::for_each_in_order(const std::function<void(const MemoryRecord&)>& fn) const {
    if(root_ == nullptr){
        return;
    }

    inorder(root_, fn);
}

void MemoryIndex::clear() {
    if(root_ == nullptr){
        return;
    }

    while(root_ != nullptr){
        remove(root_->rec.id);
    }

    root_ = nullptr;
    count_ = 0;
}

void MemoryIndex::destruct(Node* n) {
    if(n == nullptr){
        return;
    }

    if(n->left == nullptr && n->right == nullptr){
        delete n;
        return;
    }

    destruct(n->left);
    destruct(n->right);
    delete n;
}

std::size_t MemoryIndex::height(const Node* n) {

    if(n == nullptr){
        return 0;
    }

    return 1 + std::max(height(n->left), height(n->right));
}

void MemoryIndex::inorder(const Node* n, const std::function<void(const MemoryRecord&)>& fn) {
    if(n == nullptr){
        return;
    }

    if(n->left == nullptr && n->right == nullptr){
        fn(n->rec);
        return;
    }

    inorder(n->left, fn);
    fn(n->rec);
    inorder(n->right, fn);
}


bool MemoryIndex::case1(Node* parent, Node* node) {
    if(node->left == nullptr && node->right == nullptr) {
        if(parent == nullptr){
            root_ = nullptr;
        } else if (parent->left == node) {
            parent->left = nullptr;
        } else {
            parent->right = nullptr;
        }

        return true;
    }

    return false;
}

bool MemoryIndex::case2(Node* parent, Node* node) {
    if (node->left != nullptr && node->right == nullptr){
        if(parent == nullptr) {
            root_ = node->left;
        } else if (parent->left == node) {
            parent->left = node->left;
        } else {
            parent->right = node->left;
        }

        return true;

    } else if(node->left == nullptr && node->right != nullptr){
        if(parent == nullptr){
            root_ = node->right;
        } else if(parent->left == node){
            parent->left = node->right;
        } else {
            parent->right = node->right;
        }

        return true;
    }

    return false;
}

void MemoryIndex::case3(Node* parent, Node* node) {
    Node* successor = node->right;
    Node* old = node;

    while(successor->left != nullptr){
        old = successor;
        successor = successor->left;
    }

    successor->left = nullptr;

    if(!case1(old, successor)){
        case2(old, successor);
    }

    successor->left = node->left;
    successor->right = node->right;

    if(parent == nullptr){
        root_ = successor;
    } else if(parent->left == node){
        parent->left = successor;
    } else {
        parent->right = successor;
    }
}

