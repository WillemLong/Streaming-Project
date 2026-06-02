#include "recommender.h"
#include <cmath>
#include <algorithm>
#include <unordered_map>

namespace streamflix {

Recommender::Recommender(
        const std::vector<std::unique_ptr<Content>>& content,
        const std::vector<std::unique_ptr<User>>&    users)
    : content_(content)
    , users_(users)
    , contentCount_(static_cast<int>(content.size()))
{
    for (int i = 0; i < static_cast<int>(users_.size()); i++)
        userIndex_[users_[i]->username] = i;
}

double Recommender::cosineSim(const User& a, const User& b) const {
    if (a.watchSet.empty() || b.watchSet.empty()) return 0.0;

    int dot = 0;

    const auto& smaller = (a.watchSet.size() <= b.watchSet.size()) ? a : b;
    const auto& larger  = (a.watchSet.size() <= b.watchSet.size()) ? b : a;
    for (ContentID id : smaller.watchSet)
        if (larger.watchSet.count(id)) dot++;

    double normA = std::sqrt(static_cast<double>(a.watchSet.size()));
    double normB = std::sqrt(static_cast<double>(b.watchSet.size()));
    return dot / (normA * normB);
}

std::vector<ContentID> Recommender::recommend(
        const std::string& username,
        ContentID seedContent,
        int k) const
{
    auto it = userIndex_.find(username);
    if (it == userIndex_.end()) return {-1};

    const User& target = *users_[it->second];

    std::vector<const User*> neighbors;
    if (seedContent >= 0 && seedContent < contentCount_) {
        for (const auto& u : users_) {
            if (u->username == username) continue;
            if (u->hasWatched(seedContent))
                neighbors.push_back(u.get());
        }
    }

    if (neighbors.empty()) return {-1};

    std::unordered_map<ContentID, double> scores;

    for (const User* nbr : neighbors) {
        double sim = cosineSim(target, *nbr);
        if (sim <= 0.0) continue;

        for (ContentID cid : nbr->watchHistory) {
            if (cid == seedContent)       continue;
            if (target.hasWatched(cid))   continue;
            scores[cid] += sim;
        }
    }

    if (scores.empty()) return {-1};

    std::vector<std::pair<ContentID, double>> ranked(scores.begin(), scores.end());
    std::sort(ranked.begin(), ranked.end(),
              [](const auto& x, const auto& y){ return x.second > y.second; });

    std::vector<ContentID> results;
    for (int i = 0; i < k && i < static_cast<int>(ranked.size()); i++)
        results.push_back(ranked[i].first);

    return results;
}

ContentID Recommender::suggestSimilar(const std::string& username,
                                       ContentID seedContent) const {
    auto v = recommend(username, seedContent, 1);
    return v.empty() ? -1 : v[0];
}

}