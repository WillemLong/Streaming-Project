#pragma once
#include <string>
#include <vector>
#include <iostream>
#include <memory>

namespace streamflix {

class Content {
public:
    Content(int id, std::string name, int numReviews, int totalStars, int rating);
    virtual ~Content() = default;

    int         id()     const;
    std::string name()   const;
    int         rating() const;

    const std::vector<std::string>& viewers() const;
    bool hasViewed(const std::string& username) const;
    void addViewer(const std::string& username);

    void   addReview(int stars);
    double avgRating() const;

    virtual void display(std::ostream& out) const;
    virtual std::string type() const = 0;

protected:
    virtual const char** ratingLabels() const = 0;

private:
    int id_;
    std::string name_;
    int numReviews_;
    int totalStars_;
    int rating_;
    std::vector<std::string> viewers_;
};

class Movie : public Content {
public:
    Movie(int id, std::string name, int numReviews, int totalStars, int rating);

    std::string type() const override { return "movie"; }

protected:
    const char** ratingLabels() const override;
};

class Series : public Content {
public:
    Series(int id, std::string name, int numReviews, int totalStars,
           int rating, int episodes);

    int episodes() const;
    std::string type() const override { return "series"; }
    void display(std::ostream& out) const override;

protected:
    const char** ratingLabels() const override;

private:
    int episodes_;
};

}