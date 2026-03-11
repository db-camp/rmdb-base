#pragma once

#include <cassert>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <shared_mutex>
#include <string>
#include <vector>

namespace lsm {

class MemTable {
public:
    // An entry: key -> optional value (nullopt = tombstone)
    struct Entry {
        std::string key;
        std::optional<std::string> value;  // nullopt = deleted
    };

    class Iterator {
    public:
        virtual ~Iterator() = default;
        virtual bool valid() const = 0;
        virtual const std::string& key() const = 0;
        virtual const std::optional<std::string>& value() const = 0;
        virtual void next() = 0;
    };

    MemTable();
    ~MemTable();

    void put(const std::string& key, const std::string& value);
    void remove(const std::string& key);  // writes tombstone
    std::optional<std::optional<std::string>> get(const std::string& key) const;

    std::unique_ptr<Iterator> scan(const std::string& start, const std::string& end) const;
    std::unique_ptr<Iterator> scan_all() const;

    size_t approximate_size() const { return approx_size_; }
    bool empty() const { return size_ == 0; }
    size_t size() const { return size_; }

    // For flushing: iterate all entries in order
    void for_each(const std::function<void(const std::string&, const std::optional<std::string>&)>& fn) const;

private:
    static constexpr int kMaxHeight = 12;
    static constexpr double kProbability = 0.25;

    struct Node {
        std::string key;
        std::optional<std::string> value;
        int height;
        Node** forward;  // array of forward pointers

        Node(int h) : height(h) {
            forward = new Node*[h]();
        }
        Node(std::string k, std::optional<std::string> v, int h)
            : key(std::move(k)), value(std::move(v)), height(h) {
            forward = new Node*[h]();
        }
        ~Node() { delete[] forward; }
    };

    int random_height();
    Node* find_ge(const std::string& key, Node** prev) const;

    Node* head_;
    int cur_height_;
    size_t size_;
    size_t approx_size_;
    mutable std::shared_mutex mu_;

    class SkipListIterator : public Iterator {
    public:
        SkipListIterator(Node* node, std::string end)
            : node_(node), end_(std::move(end)) {}

        bool valid() const override {
            return node_ != nullptr && (end_.empty() || node_->key < end_);
        }
        const std::string& key() const override { return node_->key; }
        const std::optional<std::string>& value() const override { return node_->value; }
        void next() override {
            if (node_) node_ = node_->forward[0];
        }

    private:
        Node* node_;
        std::string end_;
    };
};

}  // namespace lsm
