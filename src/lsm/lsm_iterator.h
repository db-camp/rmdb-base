#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace lsm {

// Unified iterator interface used by upper layers
class LsmIterator {
public:
    virtual ~LsmIterator() = default;
    virtual bool valid() const = 0;
    virtual const std::string& key() const = 0;
    virtual const std::string& value() const = 0;
    virtual void next() = 0;
};

// Internal: a source that can produce key-value pairs in sorted order
struct IterSource {
    virtual ~IterSource() = default;
    virtual bool valid() const = 0;
    virtual const std::string& key() const = 0;
    virtual const std::optional<std::string>& value() const = 0;
    virtual void next() = 0;
};

// Merges multiple sorted IterSources, resolving duplicates by index (lower = newer = wins).
// Skips tombstones (entries with no value).
class MergeIterator : public LsmIterator {
public:
    // sources[0] = newest (wins on duplicate key)
    explicit MergeIterator(std::vector<std::unique_ptr<IterSource>> sources);

    bool valid() const override { return valid_; }
    const std::string& key() const override { return cur_key_; }
    const std::string& value() const override { return cur_value_; }
    void next() override;

private:
    void find_next();
    int find_min_source() const;

    std::vector<std::unique_ptr<IterSource>> sources_;
    std::string cur_key_;
    std::string cur_value_;
    bool valid_;
};

}  // namespace lsm
