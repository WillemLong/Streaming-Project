#include "api.h"
#define CPPHTTPLIB_OPENSSL_SUPPORT 0
#include "../external/httplib.h"
#include "../external/json.hpp"

#include <iostream>
#include <sstream>

using json = nlohmann::json;

namespace streamflix {

namespace {

json resultToJson(const SearchResult& r) {
    json j;
    j["id"]          = r.id;
    j["name"]        = r.name;
    j["type"]        = r.type;
    j["avg_rating"]  = r.avgRating;
    j["view_count"]  = r.viewCount;
    j["rating"]      = r.ratingLabel;
    if (r.type == "series") j["episodes"] = r.episodes;
    return j;
}

httplib::Response makeError(int status, const std::string& msg) {
    json body;
    body["error"] = msg;
    httplib::Response res;
    res.status = status;
    res.set_content(body.dump(), "application/json");
    return res;
}

void safeHandle(const httplib::Request& req,
                httplib::Response&      res,
                std::function<void()>   fn)
{
    try {
        fn();
    } catch (const NotFoundError& e) {
        res.status = 404;
        res.set_content(json{{"error", e.what()}}.dump(), "application/json");
    } catch (const AuthError& e) {
        res.status = 401;
        res.set_content(json{{"error", e.what()}}.dump(), "application/json");
    } catch (const RatingLimitError& e) {
        res.status = 403;
        res.set_content(json{{"error", e.what()}}.dump(), "application/json");
    } catch (const ReviewRangeError& e) {
        res.status = 422;
        res.set_content(json{{"error", e.what()}}.dump(), "application/json");
    } catch (const ServiceError& e) {
        res.status = 400;
        res.set_content(json{{"error", e.what()}}.dump(), "application/json");
    } catch (const std::exception& e) {
        std::cerr << "[API] Unhandled exception: " << e.what() << "\n";
        res.status = 500;
        res.set_content(json{{"error", "Internal server error"}}.dump(), "application/json");
    }
}

} 
RestAPI::RestAPI(std::shared_ptr<StreamService> svc, int port)
    : svc_(std::move(svc))
    , server_(std::make_unique<httplib::Server>())
    , port_(port)
{
    registerRoutes();
}

RestAPI::~RestAPI() { stop(); }

void RestAPI::stop()  { server_->stop(); }

void RestAPI::run() {
    std::cout << "[streamflix] API listening on http://localhost:" << port_ << "\n";
    server_->listen("0.0.0.0", port_);
}

void RestAPI::registerRoutes() {
    server_->Get("/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(R"({"status":"ok"})", "application/json");
    });


    server_->Get("/content", [this](const httplib::Request& req, httplib::Response& res) {
        safeHandle(req, res, [&]{
            std::string q = req.has_param("q") ? req.get_param_value("q") : "*";
            auto items = svc_->search(q);
            json arr = json::array();
            for (auto& r : items) arr.push_back(resultToJson(r));
            json body;
            body["results"] = arr;
            body["count"]   = arr.size();
            res.set_content(body.dump(), "application/json");
        });
    });

    server_->Get(R"(/content/(\d+))",
                 [this](const httplib::Request& req, httplib::Response& res) {
        safeHandle(req, res, [&]{
            int id = std::stoi(req.matches[1]);
            auto r  = svc_->getContent(id);
            res.set_content(resultToJson(r).dump(), "application/json");
        });
    });

    server_->Post("/content/movie",
                  [this](const httplib::Request& req, httplib::Response& res) {
        safeHandle(req, res, [&]{
            auto body   = json::parse(req.body);
            std::string name = body.at("name");
            int rating       = body.at("rating");
            svc_->addMovie(name, rating);
            res.status = 201;
            res.set_content(R"({"status":"created"})", "application/json");
        });
    });

    server_->Post("/content/series",
                  [this](const httplib::Request& req, httplib::Response& res) {
        safeHandle(req, res, [&]{
            auto body   = json::parse(req.body);
            std::string name = body.at("name");
            int rating       = body.at("rating");
            int episodes     = body.at("episodes");
            svc_->addSeries(name, rating, episodes);
            res.status = 201;
            res.set_content(R"({"status":"created"})", "application/json");
        });
    });

    server_->Post("/users", [this](const httplib::Request& req, httplib::Response& res) {
        safeHandle(req, res, [&]{
            auto body = json::parse(req.body);
            std::string uname = body.at("username");
            int limit         = body.at("rating_limit");
            svc_->addUser(uname, limit);
            res.status = 201;
            res.set_content(R"({"status":"created"})", "application/json");
        });
    });

    server_->Post(R"(/users/([^/]+)/login)",
                  [this](const httplib::Request& req, httplib::Response& res) {
        safeHandle(req, res, [&]{
            std::string uname = req.matches[1];
            auto session = svc_->login(uname);
            json body;
            body["username"]     = session.username;
            body["rating_limit"] = session.ratingLimit;
            res.set_content(body.dump(), "application/json");
        });
    });

    server_->Post(R"(/users/([^/]+)/logout)",
                  [this](const httplib::Request& req, httplib::Response& res) {
        safeHandle(req, res, [&]{
            svc_->logout(req.matches[1].str());
            res.set_content(R"({"status":"ok"})", "application/json");
        });
    });

    server_->Get(R"(/users/([^/]+)/history)",
                 [this](const httplib::Request& req, httplib::Response& res) {
        safeHandle(req, res, [&]{
            auto items = svc_->watchHistory(req.matches[1].str());
            json arr = json::array();
            for (auto& r : items) arr.push_back(resultToJson(r));
            json body;
            body["history"] = arr;
            res.set_content(body.dump(), "application/json");
        });
    });


    server_->Post(R"(/users/([^/]+)/watch)",
                  [this](const httplib::Request& req, httplib::Response& res) {
        safeHandle(req, res, [&]{
            std::string uname = req.matches[1];
            auto body = json::parse(req.body);
            int cid = body.at("content_id");
            svc_->watch(uname, cid);
            res.set_content(R"({"status":"ok"})", "application/json");
        });
    });

    server_->Post(R"(/users/([^/]+)/review)",
                  [this](const httplib::Request& req, httplib::Response& res) {
        safeHandle(req, res, [&]{
            std::string uname = req.matches[1];
            auto body  = json::parse(req.body);
            int cid    = body.at("content_id");
            int stars  = body.at("stars");
            svc_->review(uname, cid, stars);
            res.set_content(R"({"status":"ok"})", "application/json");
        });
    });


    server_->Get(R"(/users/([^/]+)/recommend)",
                 [this](const httplib::Request& req, httplib::Response& res) {
        safeHandle(req, res, [&]{
            std::string uname = req.matches[1];
            if (!req.has_param("seed")) {
                res.status = 400;
                res.set_content(R"({"error":"missing ?seed= param"})", "application/json");
                return;
            }
            int seed = std::stoi(req.get_param_value("seed"));
            int k    = req.has_param("k") ? std::stoi(req.get_param_value("k")) : 5;

            auto items = svc_->recommend(uname, seed, k);
            json arr = json::array();
            for (auto& r : items) arr.push_back(resultToJson(r));
            json body;
            body["recommendations"] = arr;
            res.set_content(body.dump(), "application/json");
        });
    });
}

}