#pragma once
#include <string>
#include <vector>
#include <memory>
#include <stdexcept>
#include <sqlite3.h>
#include "content.h"
#include "user.h"

namespace streamflix {

class DatabaseError : public std::runtime_error {
public:
    explicit DatabaseError(const std::string& msg) : std::runtime_error(msg) {}
};

class Database {
public:
    explicit Database(const std::string& path);
    ~Database();

    Database(const Database&)            = delete;
    Database& operator=(const Database&) = delete;

    void initialize(); 


    void   upsertContent(const Content& c);
    void   recordViewer(ContentID cid, const std::string& username);
    void   addReview(ContentID cid, int stars);

    std::vector<std::unique_ptr<Content>> loadAllContent();

    void   upsertUser(const User& u);
    void   recordWatch(const std::string& username, ContentID cid);

    std::vector<std::unique_ptr<User>> loadAllUsers();

private:
    sqlite3* db_ = nullptr;

    void exec(const std::string& sql);
    sqlite3_stmt* prepare(const std::string& sql);
};

} 