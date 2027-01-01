#include "cpp-news-feed.hpp"

std::shared_ptr<app::subscriptions::NewsFeed> app::subscriptions::NewsFeed::create() {
    return std::make_shared<CppNewsFeed>();
}
