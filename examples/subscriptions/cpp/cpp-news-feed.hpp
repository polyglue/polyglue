#ifndef SUBSCRIPTIONS_CPP_NEWS_FEED_HPP
#define SUBSCRIPTIONS_CPP_NEWS_FEED_HPP

#include <memory>
#include <optional>
#include <string>
#include <subscriptions/Neighbor.hpp>
#include <subscriptions/NewsFeed.hpp>
#include <subscriptions/Reader.hpp>
#include <subscriptions/Subscription.hpp>
#include <utility>
#include <vector>

namespace app::subscriptions {

// The reader C++ puts in the subscriptions it hands to a neighbor.
class CppReader final : public Reader {
   public:
    void read(std::string topic) override {
        storedTopic = std::move(topic);
    }

    std::string storedTopic;
};

class CppNewsFeed final : public NewsFeed {
   public:
    // Keeps the reader of the subscription and the optional fallback, and returns how many readers the feed holds.
    int32_t subscribe(Subscription subscription, std::optional<std::shared_ptr<Reader>> fallback) override {
        storedReaders.push_back(std::move(subscription.reader));

        if (fallback) {
            storedReaders.push_back(std::move(*fallback));
        }

        return static_cast<int32_t>(storedReaders.size());
    }

    int32_t publish(std::string topic) override {
        for (const auto& reader : storedReaders) {
            reader->read(topic);
        }

        return static_cast<int32_t>(storedReaders.size());
    }

    std::optional<std::shared_ptr<Reader>> latest() override {
        if (storedReaders.empty()) {
            return std::nullopt;
        }

        return storedReaders.back();
    }

    // Hands the neighbor a subscription with a C++ reader and returns the subscription the neighbor gives back.
    Subscription lend(std::shared_ptr<Neighbor> neighbor, std::string topic) override {
        return neighbor->borrow(Subscription{std::move(topic), std::make_shared<CppReader>()});
    }

   private:
    std::vector<std::shared_ptr<Reader>> storedReaders;
};

}  // namespace app::subscriptions

#endif
