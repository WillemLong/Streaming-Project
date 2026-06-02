#include "content.h"
#include <iomanip>
#include <algorithm>

namespace streamflix {

Content::Content(int id, std::string name, int numReviews, int totalStars, int rating)
    : id_(id)
    , name_(std::move(name))
    , numReviews_(numReviews)
    , totalStars_(totalStars)
    , rating_(rating)
{}

int         Content::id()     const { return id_; }
std::string Content::name()   const { return name_; }
int         Content::rating() const { return rating_; }

const std::vector<std::string>& Content::viewers() const { return viewers_; }

bool Content::hasViewed(const std::string& username) const {
    return std::find(viewers_.begin(), viewers_.end(), username) != viewers_.end();
}

void Content::addViewer(const std::string& username) {
    if (!hasViewed(username))
        viewers_.push_back(username);
}

void Content::addReview(int stars) {
    numReviews_++;
    totalStars_ += stars;
}

double Content::avgRating() const {
    if (numReviews_ == 0) return 0.0;
    return static_cast<double>(totalStars_) / numReviews_;
}

void Content::display(std::ostream& out) const {
    out << "========\n";
    out << "ID:      " << id_   << "\n";
    out << "Name:    " << name_ << "\n";
    out << "Views:   " << viewers_.size() << "\n";
    out << "Rating:  " << std::fixed << std::setprecision(1) << avgRating() << " / 5\n";

    const char** labels = ratingLabels();
    if (rating_ >= 0 && rating_ < 5)
        out << "Rated:   " << labels[rating_] << "\n";
}

Movie::Movie(int id, std::string name, int nr, int ts, int rating)
    : Content(id, std::move(name), nr, ts, rating)
{}

const char** Movie::ratingLabels() const {
    static const char* labels[] = {"G", "G", "PG", "PG-13", "R"};
    return labels;
}


Series::Series(int id, std::string name, int nr, int ts, int rating, int episodes)
    : Content(id, std::move(name), nr, ts, rating)
    , episodes_(episodes)
{}

int Series::episodes() const { return episodes_; }

const char** Series::ratingLabels() const {
    static const char* labels[] = {"TV-Y", "TV-G", "TV-PG", "TV-14", "TV-MA"};
    return labels;
}

void Series::display(std::ostream& out) const {
    Content::display(out);
    out << "Episodes: " << episodes_ << "\n";
}

}