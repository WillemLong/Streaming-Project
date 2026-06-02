#include "service.h"
#include <algorithm>
#include <sstream>

namespace streamflix {

StreamService::StreamService(std::unique_ptr<Database> db)
    : db_(std::move(db))
{
    db_->initialize();
    reload();
}

void StreamService::reload() {
    content_    = db_->loadAllContent();
    users_      = db_->loadAllUsers();

    contentIdx_.clear();
    userIdx_.clear();

    for (int i = 0; i < static_cast<int>(content_.size()); i++)
        contentIdx_[content_[i]->id()] = i;

    for (int i = 0; i < static_cast<int>(users_.size()); i++)
        userIdx_[users_[i]->username] = i;

    rebuildRecommender();
}

void StreamService::rebuildRecommender() {
    recommender_ = std::make_unique<Recommender>(content_, users_);
}



Content* StreamService::findContent(ContentID id) const {
    auto it = contentIdx_.find(id);
    if (it == contentIdx_.end())
        throw NotFoundError("Content not found: " + std::to_string(id));
    return content_[it->second].get();
}

User* StreamService::findUser(const std::string& username) const {
    auto it = userIdx_.find(username);
    if (it == userIdx_.end())
        throw NotFoundError("User not found: " + username);
    return users_[it->second].get();
}

void StreamService::requireSession(const std::string& username) const {
    if (!isLoggedIn(username))
        throw AuthError("Not logged in: " + username);
}

SearchResult StreamService::toResult(const Content& c) const {
    SearchResult r;
    r.id        = c.id();
    r.name      = c.name();
    r.type      = c.type();
    r.avgRating = c.avgRating();
    r.viewCount = static_cast<int>(c.viewers().size());
    r.episodes  = 0;

    const char** labels = nullptr;
    if (c.type() == "movie") {
        static const char* ml[] = {"G","G","PG","PG-13","R"};
        r.ratingLabel = (c.rating() >= 0 && c.rating() < 5) ? ml[c.rating()] : "NR";
    } else {
        static const char* sl[] = {"TV-Y","TV-G","TV-PG","TV-14","TV-MA"};
        r.ratingLabel = (c.rating() >= 0 && c.rating() < 5) ? sl[c.rating()] : "NR";
        if (const auto* s = dynamic_cast<const Series*>(&c))
            r.episodes = s->episodes();
    }
    return r;
}


UserSession StreamService::login(const std::string& username) {
    User* u = findUser(username);
    sessions_[username] = true;
    return {u->username, u->ratingLimit};
}

void StreamService::logout(const std::string& username) {
    sessions_.erase(username);
}

bool StreamService::isLoggedIn(const std::string& username) const {
    auto it = sessions_.find(username);
    return it != sessions_.end() && it->second;
}



std::vector<SearchResult> StreamService::search(const std::string& query) const {
    std::vector<SearchResult> results;
    for (const auto& c : content_) {
        if (query == "*" || c->name().find(query) != std::string::npos)
            results.push_back(toResult(*c));
    }
    return results;
}

SearchResult StreamService::getContent(ContentID id) const {
    return toResult(*findContent(id));
}


void StreamService::watch(const std::string& username, ContentID id) {
    requireSession(username);
    User*    u = findUser(username);
    Content* c = findContent(id);

    if (c->rating() > u->ratingLimit)
        throw RatingLimitError("Content rated above your viewing limit");

    u->watch(id);
    c->addViewer(username);

    db_->recordWatch(username, id);
    db_->recordViewer(id, username);

    rebuildRecommender();
}

void StreamService::review(const std::string& username, ContentID id, int stars) {
    requireSession(username);
    if (stars < 0 || stars > 5)
        throw ReviewRangeError("Stars must be between 0 and 5");

    findContent(id)->addReview(stars);
    db_->addReview(id, stars);
}

std::vector<SearchResult> StreamService::watchHistory(const std::string& username) const {
    requireSession(username);
    User* u = findUser(username);

    std::vector<SearchResult> results;
    for (ContentID cid : u->watchHistory) {
        try { results.push_back(toResult(*findContent(cid))); }
        catch (...) {} 
    }
    return results;
}

std::vector<SearchResult> StreamService::recommend(
        const std::string& username, ContentID seedId, int k) const
{
    requireSession(username);
    findContent(seedId); 

    auto cids = recommender_->recommend(username, seedId, k);

    std::vector<SearchResult> results;
    for (ContentID cid : cids) {
        if (cid < 0) continue;
        try { results.push_back(toResult(*findContent(cid))); }
        catch (...) {}
    }
    return results;
}



static int nextContentId(const std::vector<std::unique_ptr<Content>>& content) {
    int mx = -1;
    for (const auto& c : content)
        if (c->id() > mx) mx = c->id();
    return mx + 1;
}

void StreamService::addMovie(const std::string& name, int rating) {
    int id = nextContentId(content_);
    Movie m(id, name, 0, 0, rating);
    db_->upsertContent(m);
    reload();
}

void StreamService::addSeries(const std::string& name, int rating, int episodes) {
    int id = nextContentId(content_);
    Series s(id, name, 0, 0, rating, episodes);
    db_->upsertContent(s);
    reload();
}

void StreamService::addUser(const std::string& username, int ratingLimit) {
    User u(username, ratingLimit);
    db_->upsertUser(u);
    reload();
}

} 