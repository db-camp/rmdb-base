#include "lsm_iterator.h"

namespace lsm {

MergeIterator::MergeIterator(std::vector<std::unique_ptr<IterSource>> sources)
    : sources_(std::move(sources)), valid_(false) {
    find_next();
}

int MergeIterator::find_min_source() const {
    int best = -1;
    for (int i = 0; i < static_cast<int>(sources_.size()); i++) {
        if (!sources_[i] || !sources_[i]->valid()) continue;
        if (best < 0 || sources_[i]->key() < sources_[best]->key()) {
            best = i;
        } else if (sources_[i]->key() == sources_[best]->key() && i < best) {
            best = i;  // lower index = newer, wins
        }
    }
    return best;
}

void MergeIterator::find_next() {
    while (true) {
        int best = find_min_source();
        if (best < 0) {
            valid_ = false;
            return;
        }

        std::string key = sources_[best]->key();
        auto& val = sources_[best]->value();
        bool is_tombstone = !val.has_value();

        // Advance best source
        sources_[best]->next();

        // Skip all other sources that have the same key
        for (int i = 0; i < static_cast<int>(sources_.size()); i++) {
            if (i == best) continue;
            if (sources_[i] && sources_[i]->valid() && sources_[i]->key() == key) {
                sources_[i]->next();
            }
        }

        if (!is_tombstone) {
            cur_key_ = std::move(key);
            cur_value_ = *val;
            valid_ = true;
            return;
        }
        // tombstone: skip and continue
    }
}

void MergeIterator::next() {
    find_next();
}

}  // namespace lsm
