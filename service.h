#pragma once
#include <string>
#include <vector>
#include <memory>
#include <stdexcept>
#include <unordered_map>
#include "content.h"
#include "user.h"
#include "database.h"
#include "recommender.h"

namespace streamflix {

struct ServiceError      : std::runtime_error { using runtime_error::runtime_error; };
struct NotFoundError     : ServiceError       { using ServiceError::ServiceError; };
struct AuthError         : ServiceError       { using ServiceError::ServiceError; };
struct RatingLimitError  : ServiceError       { using ServiceError::ServiceError; };
struct ReviewRangeError  : std::range_error   { using range_error::range_error; };

struct SearchResult {
    ContentID   id;
    std::string name;
    std::string type;
    double      avgRating;
    int         viewCount;
    std::string ratingLabel;
    int         episodes;
};

struct UserSession {
    std::string username;
    int         ratingLimit;
};

class StreamService {
public:
    explicit StreamService(std::unique_ptr<Database> db);

    UserSession login(const std::string& username);
    void        logout(const std::string& username);
    bool        isLoggedIn(const std::string& username) const;


    std::vector<SearchResult> search(const std::string& query) const;
    SearchResult              getContent(ContentID id) const;


    void watch(const std::string& username, ContentID id);
    void review(const std::string& username, ContentID id, int stars);

    std::vector<SearchResult>  watchHistory(const std::string& username) const;
    std::vector<SearchResult>  recommend(const std::string& username,
                                          ContentID seedId, int k = 5) const;

    void addMovie(const std::string& name, int rating);
    void addSeries(const std::string& name, int rating, int episodes);
    void addUser(const std::string& username, int ratingLimit);

    void reload();

private:
    Content*    findContent(ContentID id) const;
    User*       findUser(const std::string& username) const;
    void        requireSession(const std::string& username) const;
    SearchResult toResult(const Content& c) const;
    void        rebuildRecommender();

    std::unique_ptr<Database>  db_;
    std::unique_ptr<Recommender> recommender_;

    std::vector<std::unique_ptr<Content>> content_;
    std::vector<std::unique_ptr<User>>    users_;

    std::unordered_map<std::string, int> userIdx_;
    std::unordered_map<ContentID, int>   contentIdx_;
    std::unordered_map<std::string, bool> sessions_;
};

} // namespace streamflix