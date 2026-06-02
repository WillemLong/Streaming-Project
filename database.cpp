#include "database.h"
#include <sstream>
#include <iostream>

namespace streamflix {

Database::Database(const std::string& path) {
    if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
        std::string err = sqlite3_errmsg(db_);
        sqlite3_close(db_);
        throw DatabaseError("Cannot open database: " + err);
    }
    exec("PRAGMA journal_mode=WAL;");
    exec("PRAGMA foreign_keys=ON;");
}

Database::~Database() {
    if (db_) sqlite3_close(db_);
}

void Database::initialize() {
    exec(R"(
        CREATE TABLE IF NOT EXISTS content (
            id          INTEGER PRIMARY KEY,
            name        TEXT    NOT NULL,
            type        TEXT    NOT NULL CHECK(type IN ('movie','series')),
            num_reviews INTEGER NOT NULL DEFAULT 0,
            total_stars INTEGER NOT NULL DEFAULT 0,
            rating      INTEGER NOT NULL CHECK(rating BETWEEN 0 AND 4),
            episodes    INTEGER NOT NULL DEFAULT 0
        );
    )");

    exec(R"(
        CREATE TABLE IF NOT EXISTS viewers (
            content_id INTEGER NOT NULL REFERENCES content(id),
            username   TEXT    NOT NULL,
            PRIMARY KEY (content_id, username)
        );
    )");

    exec(R"(
        CREATE TABLE IF NOT EXISTS users (
            username     TEXT    PRIMARY KEY,
            rating_limit INTEGER NOT NULL CHECK(rating_limit BETWEEN 0 AND 4)
        );
    )");

    exec(R"(
        CREATE TABLE IF NOT EXISTS watch_history (
            username   TEXT    NOT NULL REFERENCES users(username),
            content_id INTEGER NOT NULL REFERENCES content(id),
            watched_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            PRIMARY KEY (username, content_id)
        );
    )");

    exec("CREATE INDEX IF NOT EXISTS idx_viewers_cid ON viewers(content_id);");
    exec("CREATE INDEX IF NOT EXISTS idx_history_user ON watch_history(username);");
}

void Database::exec(const std::string& sql) {
    char* errmsg = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errmsg) != SQLITE_OK) {
        std::string err(errmsg);
        sqlite3_free(errmsg);
        throw DatabaseError("SQL error: " + err + "\nQuery: " + sql);
    }
}

sqlite3_stmt* Database::prepare(const std::string& sql) {
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
        throw DatabaseError("Prepare failed: " + std::string(sqlite3_errmsg(db_)));
    return stmt;
}

void Database::upsertContent(const Content& c) {
    const std::string sql = R"(
        INSERT INTO content(id, name, type, num_reviews, total_stars, rating, episodes)
        VALUES (?, ?, ?, ?, ?, ?, ?)
        ON CONFLICT(id) DO UPDATE SET
            name        = excluded.name,
            num_reviews = excluded.num_reviews,
            total_stars = excluded.total_stars,
            rating      = excluded.rating,
            episodes    = excluded.episodes;
    )";

    sqlite3_stmt* stmt = prepare(sql);
    int ep = 0;
    if (const auto* s = dynamic_cast<const Series*>(&c)) ep = s->episodes();

    sqlite3_bind_int (stmt, 1, c.id());
    sqlite3_bind_text(stmt, 2, c.name().c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, c.type().c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (stmt, 4, 0); 
    sqlite3_bind_int (stmt, 5, 0);
    sqlite3_bind_int (stmt, 6, c.rating());
    sqlite3_bind_int (stmt, 7, ep);

    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void Database::recordViewer(ContentID cid, const std::string& username) {
    const std::string sql =
        "INSERT OR IGNORE INTO viewers(content_id, username) VALUES (?, ?);";
    sqlite3_stmt* stmt = prepare(sql);
    sqlite3_bind_int (stmt, 1, cid);
    sqlite3_bind_text(stmt, 2, username.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void Database::addReview(ContentID cid, int stars) {
    const std::string sql =
        "UPDATE content SET num_reviews = num_reviews + 1, "
        "total_stars = total_stars + ? WHERE id = ?;";
    sqlite3_stmt* stmt = prepare(sql);
    sqlite3_bind_int(stmt, 1, stars);
    sqlite3_bind_int(stmt, 2, cid);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

std::vector<std::unique_ptr<Content>> Database::loadAllContent() {
    std::vector<std::unique_ptr<Content>> result;

    const std::string sql =
        "SELECT id, name, type, num_reviews, total_stars, rating, episodes "
        "FROM content ORDER BY id;";
    sqlite3_stmt* stmt = prepare(sql);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        int         id      = sqlite3_column_int (stmt, 0);
        std::string name    = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        std::string type    = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        int         nr      = sqlite3_column_int (stmt, 3);
        int         ts      = sqlite3_column_int (stmt, 4);
        int         rating  = sqlite3_column_int (stmt, 5);
        int         ep      = sqlite3_column_int (stmt, 6);

        std::unique_ptr<Content> c;
        if (type == "movie")
            c = std::make_unique<Movie>(id, name, nr, ts, rating);
        else
            c = std::make_unique<Series>(id, name, nr, ts, rating, ep);

        result.push_back(std::move(c));
    }
    sqlite3_finalize(stmt);

    for (auto& c : result) {
        sqlite3_stmt* vs = prepare(
            "SELECT username FROM viewers WHERE content_id = ?;");
        sqlite3_bind_int(vs, 1, c->id());
        while (sqlite3_step(vs) == SQLITE_ROW) {
            std::string uname = reinterpret_cast<const char*>(sqlite3_column_text(vs, 0));
            c->addViewer(uname);
        }
        sqlite3_finalize(vs);
    }

    return result;
}

void Database::upsertUser(const User& u) {
    const std::string sql =
        "INSERT INTO users(username, rating_limit) VALUES (?, ?) "
        "ON CONFLICT(username) DO UPDATE SET rating_limit = excluded.rating_limit;";
    sqlite3_stmt* stmt = prepare(sql);
    sqlite3_bind_text(stmt, 1, u.username.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (stmt, 2, u.ratingLimit);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void Database::recordWatch(const std::string& username, ContentID cid) {
    const std::string sql =
        "INSERT OR IGNORE INTO watch_history(username, content_id) VALUES (?, ?);";
    sqlite3_stmt* stmt = prepare(sql);
    sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (stmt, 2, cid);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

std::vector<std::unique_ptr<User>> Database::loadAllUsers() {
    std::vector<std::unique_ptr<User>> result;

    sqlite3_stmt* stmt = prepare(
        "SELECT username, rating_limit FROM users;");

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        std::string uname = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        int limit = sqlite3_column_int(stmt, 1);
        result.push_back(std::make_unique<User>(uname, limit));
    }
    sqlite3_finalize(stmt);

    for (auto& u : result) {
        sqlite3_stmt* hs = prepare(
            "SELECT content_id FROM watch_history WHERE username = ? "
            "ORDER BY watched_at;");
        sqlite3_bind_text(hs, 1, u->username.c_str(), -1, SQLITE_TRANSIENT);
        while (sqlite3_step(hs) == SQLITE_ROW)
            u->watch(sqlite3_column_int(hs, 0));
        sqlite3_finalize(hs);
    }

    return result;
}

}