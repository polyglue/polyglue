#ifndef OBJC_TASKS_CPP_BAKERY_HPP
#define OBJC_TASKS_CPP_BAKERY_HPP

#include <atomic>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <tasks/Baker.hpp>
#include <tasks/Bakery.hpp>
#include <tasks/Brand.hpp>
#include <tasks/Glaze.hpp>
#include <tasks/Inspect.hpp>
#include <tasks/Issue.hpp>
#include <tasks/Order.hpp>
#include <tasks/Oven.hpp>
#include <tasks/Progress.hpp>
#include <tasks/Receipt.hpp>
#include <tasks/Spoil.hpp>
#include <tasks/Step.hpp>
#include <tasks/Survey.hpp>
#include <tasks/Taster.hpp>
#include <tasks/Transform.hpp>
#include <tasks/Tray.hpp>
#include <thread>
#include <utility>
#include <vector>

namespace fixture {

using Loaves = decltype(std::declval<tasks::Bakery&>().loaves(0));
using Crumbs = decltype(std::declval<tasks::Bakery&>().crumbs());
using Burnt = decltype(std::declval<tasks::Bakery&>().burnt());
using Tickets = decltype(std::declval<tasks::Bakery&>().tickets(0));
using Labels = decltype(std::declval<tasks::Bakery&>().labels());
using Slips = decltype(std::declval<tasks::Bakery&>().slips());
using Batch = decltype(std::declval<tasks::Bakery&>().batch(0).get());

// A C++ bakery that completes async calls, calls the blocks Objective-C passes, awaits an Objective-C baker and produces streams from worker threads.
class CppBakery final : public tasks::Bakery {
   public:
    ~CppBakery() override;
    void count(tasks::Order order, polyglue::Completion<int32_t> completion) override;
    void repeat(tasks::Order order, polyglue::Completion<tasks::Order> completion) override;
    void reset(polyglue::Completion<void> completion) override;
    void find(std::string name, polyglue::Completion<std::optional<std::string>> completion) override;
    void open(std::string name, polyglue::Completion<std::shared_ptr<tasks::Receipt>> completion) override;
    void flag(bool on, polyglue::Completion<bool> completion) override;
    void refuse(polyglue::Completion<int32_t> completion) override;
    int32_t progress(int32_t steps, tasks::Progress report) override;
    void keep(tasks::Progress report) override;
    int32_t fire(int32_t done) override;
    std::string apply(tasks::Transform transform, std::string text) override;
    int32_t visit(std::shared_ptr<tasks::Taster> taster) override;
    int32_t serve() override;
    int32_t served(std::shared_ptr<tasks::Baker> baker) override;
    std::shared_ptr<tasks::Baker> hand(std::shared_ptr<tasks::Baker> baker) override;
    Loaves loaves(int32_t count) override;
    Crumbs crumbs() override;
    bool crumbsStopped() override;
    Burnt burnt() override;
    Tickets tickets(int32_t count) override;
    Labels labels() override;
    Slips slips() override;
    void batch(int32_t count, polyglue::Completion<Batch> completion) override;
    int64_t rolled(std::shared_ptr<tasks::Oven> oven) override;
    std::string named(std::shared_ptr<tasks::Oven> oven) override;
    int32_t spoiled(std::shared_ptr<tasks::Oven> oven) override;
    int64_t stopEarly(std::shared_ptr<tasks::Oven> oven) override;
    void leave(std::shared_ptr<tasks::Oven> oven) override;
    int32_t dropped(std::shared_ptr<tasks::Oven> oven) override;
    int64_t batched() override;
    void proof(int32_t count, tasks::Step step, polyglue::Completion<int32_t> completion) override;
    int32_t kneaded() override;
    void pacing(int32_t factor, polyglue::Completion<tasks::Step> completion) override;
    void probe(int32_t count, std::optional<tasks::Step> step, polyglue::Completion<int32_t> completion) override;
    void stack(tasks::Tray tray, polyglue::Completion<std::string> completion) override;
    std::string restack(std::string text) override;
    std::string awaited() override;
    std::string inspect(tasks::Inspect inspect) override;
    std::string issued(tasks::Issue issue) override;
    std::string labelWith(std::shared_ptr<tasks::Taster> taster) override;
    tasks::Step multiplier(int32_t factor) override;
    int32_t steppedWith(std::shared_ptr<tasks::Taster> taster) override;
    int32_t sparedWith(std::shared_ptr<tasks::Taster> taster) override;
    int32_t maybe(int32_t count, std::optional<tasks::Step> step) override;
    int32_t retastedWith(std::shared_ptr<tasks::Taster> taster) override;
    int32_t survey(int32_t count, tasks::Survey survey) override;
    std::string brand(tasks::Brand brand) override;
    std::string surveyedWith(std::shared_ptr<tasks::Taster> taster) override;
    std::string load(tasks::Tray tray) override;
    std::string reload(std::string text) override;
    tasks::Tray tray(std::string prefix) override;
    std::string tally(std::vector<tasks::Transform> transforms) override;
    std::vector<tasks::Transform> transforms(std::vector<std::string> prefixes) override;
    polyglue::Result<tasks::Transform, tasks::Spoil> attempt(std::string prefix) override;
    std::string trayedWith(std::shared_ptr<tasks::Taster> taster) override;
    std::string glaze(tasks::Glaze glaze) override;
    std::string reglaze(std::string text) override;
    tasks::Glaze glazeOf(std::string prefix) override;
    std::string board(std::map<std::string, tasks::Transform> transforms) override;
    std::map<std::string, tasks::Transform> boards(std::vector<std::string> prefixes) override;
    std::string glazedWith(std::shared_ptr<tasks::Taster> taster) override;

   private:
    std::optional<tasks::Tray> storedTray;
    std::optional<tasks::Glaze> storedGlaze;
    std::mutex storedLock;
    tasks::Progress storedReport;
    std::vector<std::thread> storedWorkers;
    std::atomic<bool> storedCrumbsStopped{false};
};

}  // namespace fixture

#endif
