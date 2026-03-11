#include "memtable.h"

namespace lsm {

MemTable::MemTable() : cur_height_(1), size_(0), approx_size_(0) {
    head_ = new Node(kMaxHeight);
}

MemTable::~MemTable() {
    Node* n = head_;
    while (n) {
        Node* next = n->forward[0];
        delete n;
        n = next;
    }
}

int MemTable::random_height() {
    int h = 1;
    while (h < kMaxHeight && (std::rand() & 0xFFFF) < static_cast<int>(kProbability * 0xFFFF)) {
        h++;
    }
    return h;
}

MemTable::Node* MemTable::find_ge(const std::string& key, Node** prev) const {
    Node* x = head_;
    for (int i = cur_height_ - 1; i >= 0; i--) {
        while (x->forward[i] && x->forward[i]->key < key) {
            x = x->forward[i];
        }
        if (prev) prev[i] = x;
    }
    return x->forward[0];
}

void MemTable::put(const std::string& key, const std::string& value) {
    std::unique_lock lock(mu_);

    Node* prev[kMaxHeight];
    Node* found = find_ge(key, prev);

    if (found && found->key == key) {
        // Update existing
        approx_size_ -= found->value.has_value() ? found->value->size() : 0;
        found->value = value;
        approx_size_ += value.size();
        return;
    }

    int h = random_height();
    if (h > cur_height_) {
        for (int i = cur_height_; i < h; i++) {
            prev[i] = head_;
        }
        cur_height_ = h;
    }

    Node* node = new Node(key, value, h);
    for (int i = 0; i < h; i++) {
        node->forward[i] = prev[i]->forward[i];
        prev[i]->forward[i] = node;
    }
    size_++;
    approx_size_ += key.size() + value.size() + 40;  // overhead estimate
}

void MemTable::remove(const std::string& key) {
    std::unique_lock lock(mu_);

    Node* prev[kMaxHeight];
    Node* found = find_ge(key, prev);

    if (found && found->key == key) {
        // Mark as tombstone
        approx_size_ -= found->value.has_value() ? found->value->size() : 0;
        found->value = std::nullopt;
        return;
    }

    int h = random_height();
    if (h > cur_height_) {
        for (int i = cur_height_; i < h; i++) {
            prev[i] = head_;
        }
        cur_height_ = h;
    }

    Node* node = new Node(key, std::nullopt, h);
    for (int i = 0; i < h; i++) {
        node->forward[i] = prev[i]->forward[i];
        prev[i]->forward[i] = node;
    }
    size_++;
    approx_size_ += key.size() + 40;
}

std::optional<std::optional<std::string>> MemTable::get(const std::string& key) const {
    std::shared_lock lock(mu_);
    Node* found = find_ge(key, nullptr);
    if (found && found->key == key) {
        return found->value;  // either a value or nullopt (tombstone)
    }
    return std::nullopt;  // not found at all
}

std::unique_ptr<MemTable::Iterator> MemTable::scan(const std::string& start, const std::string& end) const {
    std::shared_lock lock(mu_);
    Node* node = find_ge(start, nullptr);
    return std::make_unique<SkipListIterator>(node, end);
}

std::unique_ptr<MemTable::Iterator> MemTable::scan_all() const {
    std::shared_lock lock(mu_);
    return std::make_unique<SkipListIterator>(head_->forward[0], "");
}

void MemTable::for_each(const std::function<void(const std::string&, const std::optional<std::string>&)>& fn) const {
    std::shared_lock lock(mu_);
    Node* n = head_->forward[0];
    while (n) {
        fn(n->key, n->value);
        n = n->forward[0];
    }
}

}  // namespace lsm
