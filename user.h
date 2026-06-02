#pragma once
#include <string>
#include <vector>
#include <unordered_set>

namespace streamflix {

using ContentID = int;

struct User {
    std::string username;
    int         ratingLimit;
    std::vector<ContentID>          watchHistory;
    std::unordered_set<ContentID>   watchSet;

    User(std::string uname, int limit)
        : username(std::move(uname)), ratingLimit(limit)
    {}

    void watch(ContentID id) {
        if (watchSet.insert(id).second)
            watchHistory.push_back(id);
    }

    bool hasWatched(ContentID id) const {
        return watchSet.count(id) > 0;
    }
};

} 