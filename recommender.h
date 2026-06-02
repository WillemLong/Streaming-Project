#pragma once
#include <vector>
#include <string>
#include <unordered_map>
#include <memory>
#include "content.h"
#include "user.h"

namespace streamflix {

class Recommender {
public:
    Recommender(const std::vector<std::unique_ptr<Content>>& content,
                const std::vector<std::unique_ptr<User>>&    users);
    std::vector<ContentID> recommend(const std::string& username,
                                     ContentID          seedContent,
                                     int                k = 5) const;
    ContentID suggestSimilar(const std::string& username,
                             ContentID          seedContent) const;

private:
    double cosineSim(const User& a, const User& b) const;
    const std::vector<std::unique_ptr<Content>>& content_;
    const std::vector<std::unique_ptr<User>>&    users_;

    std::unordered_map<std::string, int> userIndex_;
    int contentCount_;
};

}