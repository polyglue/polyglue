#ifndef POLYGLUE_EXAMPLE_CPP_DOWNLOADER_HPP
#define POLYGLUE_EXAMPLE_CPP_DOWNLOADER_HPP

#include <callbacks/Brand.hpp>
#include <callbacks/Crowd.hpp>
#include <callbacks/Downloader.hpp>
#include <callbacks/Inspect.hpp>
#include <callbacks/Issue.hpp>
#include <callbacks/Label.hpp>
#include <callbacks/Parcel.hpp>
#include <callbacks/Progress.hpp>
#include <callbacks/Receipt.hpp>
#include <callbacks/Refusal.hpp>
#include <callbacks/Survey.hpp>
#include <callbacks/Tag.hpp>
#include <callbacks/Watch.hpp>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace app::callbacks::example {

// Calls the Swift closures it receives within their declared lifetimes, and keeps only the retained one.
class CppDownloader final : public app::callbacks::Downloader {
   public:
    int64_t run(int64_t size, app::callbacks::Progress progress) override;
    void keep(app::callbacks::Progress progress) override;
    bool fire(int64_t done) override;
    void forget() override;
    void escape(app::callbacks::Progress progress) override;
    int32_t late() override;
    bool audit(int64_t total, app::callbacks::Inspect inspect) override;
    int64_t settle(int64_t total, app::callbacks::Issue issue) override;
    app::callbacks::Progress pacer(int64_t step) override;
    int64_t maybe(int64_t count, std::optional<app::callbacks::Progress> progress) override;
    int64_t survey(int64_t size, app::callbacks::Survey survey) override;
    std::string brand(app::callbacks::Brand brand) override;
    std::string wrap(app::callbacks::Parcel parcel) override;
    std::string rewrap(std::string text) override;
    app::callbacks::Parcel parcel(std::string prefix) override;
    std::string tally(std::vector<app::callbacks::Label> labels) override;
    std::vector<app::callbacks::Label> labels(std::vector<std::string> prefixes) override;
    polyglue::Result<app::callbacks::Label, app::callbacks::Refusal> attempt(std::string prefix) override;
    std::string tag(app::callbacks::Tag tag) override;
    std::string retag(std::string text) override;
    app::callbacks::Tag tagOf(std::string prefix) override;
    std::string board(std::map<std::string, app::callbacks::Label> labels) override;
    std::map<std::string, app::callbacks::Label> boards(std::vector<std::string> prefixes) override;
    std::shared_ptr<app::callbacks::Receipt> issue(int64_t total) override;
    void remember(polyglue::WeakRef<app::callbacks::Receipt> receipt) override;
    int64_t recall() override;
    polyglue::WeakRef<app::callbacks::Receipt> remembered() override;
    app::callbacks::Watch watch(app::callbacks::Watch watch) override;
    polyglue::Result<polyglue::WeakRef<app::callbacks::Receipt>, std::string> occupant(std::map<std::string, polyglue::WeakRef<app::callbacks::Receipt>> named, std::string name) override;
    app::callbacks::Crowd regroup(app::callbacks::Crowd crowd) override;

   private:
    app::callbacks::Progress kept;
    app::callbacks::Progress escaped;
    std::optional<app::callbacks::Parcel> storedParcel;
    std::optional<app::callbacks::Tag> storedTag;
    polyglue::WeakRef<app::callbacks::Receipt> storedReceipt;
};

}  // namespace app::callbacks::example

#endif
