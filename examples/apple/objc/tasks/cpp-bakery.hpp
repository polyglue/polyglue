#ifndef OBJC_TASKS_CPP_BAKERY_HPP
#define OBJC_TASKS_CPP_BAKERY_HPP

#include <atomic>
#include <map>
#include <mutex>
#include <objc-tasks.hpp>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace fixture {

using Loaves = decltype(std::declval<objc_tasks::Bakery&>().loaves(0));
using Crumbs = decltype(std::declval<objc_tasks::Bakery&>().crumbs());
using Burnt = decltype(std::declval<objc_tasks::Bakery&>().burnt());
using Tickets = decltype(std::declval<objc_tasks::Bakery&>().tickets(0));
using Labels = decltype(std::declval<objc_tasks::Bakery&>().labels());
using Slips = decltype(std::declval<objc_tasks::Bakery&>().slips());
using Batch = decltype(std::declval<objc_tasks::Bakery&>().batch(0).get());

// A C++ bakery that completes async calls, calls the blocks Objective-C passes, awaits an Objective-C baker and produces streams from worker threads.
class CppBakery final : public objc_tasks::Bakery::Provider {
   public:
    ~CppBakery() override;
    void count(objc_tasks::Order order, polyglue::Completion<int32_t> completion) override;
    void repeat(objc_tasks::Order order, polyglue::Completion<objc_tasks::Order> completion) override;
    void reset(polyglue::Completion<void> completion) override;
    void find(std::string name, polyglue::Completion<std::optional<std::string>> completion) override;
    void open(std::string name, polyglue::Completion<std::shared_ptr<objc_tasks::Receipt>> completion) override;
    void flag(bool on, polyglue::Completion<bool> completion) override;
    void refuse(polyglue::Completion<int32_t> completion) override;
    int32_t progress(int32_t steps, objc_tasks::Progress report) override;
    void keep(objc_tasks::Progress report) override;
    int32_t fire(int32_t done) override;
    int32_t once(objc_tasks::Progress report) override;
    std::string apply(objc_tasks::Transform transform, std::string text) override;
    int32_t visit(std::shared_ptr<objc_tasks::Taster> taster) override;
    int32_t serve() override;
    int32_t served(std::shared_ptr<objc_tasks::Baker> baker) override;
    std::shared_ptr<objc_tasks::Baker> hand(std::shared_ptr<objc_tasks::Baker> baker) override;
    Loaves loaves(int32_t count) override;
    Crumbs crumbs() override;
    bool crumbsStopped() override;
    Burnt burnt() override;
    Tickets tickets(int32_t count) override;
    Labels labels() override;
    Slips slips() override;
    void batch(int32_t count, polyglue::Completion<Batch> completion) override;
    int64_t rolled(std::shared_ptr<objc_tasks::Oven> oven) override;
    std::string named(std::shared_ptr<objc_tasks::Oven> oven) override;
    int32_t spoiled(std::shared_ptr<objc_tasks::Oven> oven) override;
    int64_t stopEarly(std::shared_ptr<objc_tasks::Oven> oven) override;
    void leave(std::shared_ptr<objc_tasks::Oven> oven) override;
    int32_t dropped(std::shared_ptr<objc_tasks::Oven> oven) override;
    int64_t batched() override;
    void proof(int32_t count, objc_tasks::Step step, polyglue::Completion<int32_t> completion) override;
    int32_t kneaded() override;
    void pacing(int32_t factor, polyglue::Completion<objc_tasks::Step> completion) override;
    void name(objc_tasks::Transform transform, std::string text, polyglue::Completion<std::string> completion) override;
    void probe(int32_t count, std::optional<objc_tasks::Step> step, polyglue::Completion<int32_t> completion) override;
    void stack(objc_tasks::Tray tray, polyglue::Completion<std::string> completion) override;
    std::string restack(std::string text) override;
    std::string awaited() override;
    std::string inspect(objc_tasks::Inspect inspect) override;
    std::string issued(objc_tasks::Issue issue) override;
    std::string labelWith(std::shared_ptr<objc_tasks::Taster> taster) override;
    objc_tasks::Step multiplier(int32_t factor) override;
    int32_t steppedWith(std::shared_ptr<objc_tasks::Taster> taster) override;
    int32_t sparedWith(std::shared_ptr<objc_tasks::Taster> taster) override;
    int32_t maybe(int32_t count, std::optional<objc_tasks::Step> step) override;
    int32_t retastedWith(std::shared_ptr<objc_tasks::Taster> taster) override;
    int32_t survey(int32_t count, objc_tasks::Survey survey) override;
    std::string brand(objc_tasks::Brand brand) override;
    std::string surveyedWith(std::shared_ptr<objc_tasks::Taster> taster) override;
    std::string load(objc_tasks::Tray tray) override;
    std::string reload(std::string text) override;
    objc_tasks::Tray tray(std::string prefix) override;
    std::string tally(std::vector<objc_tasks::Transform> transforms) override;
    std::vector<objc_tasks::Transform> transforms(std::vector<std::string> prefixes) override;
    polyglue::Result<objc_tasks::Transform, objc_tasks::Spoil> attempt(std::string prefix) override;
    std::string trayedWith(std::shared_ptr<objc_tasks::Taster> taster) override;
    std::string glaze(objc_tasks::Glaze glaze) override;
    std::string reglaze(std::string text) override;
    objc_tasks::Glaze glazeOf(std::string prefix) override;
    std::string board(std::map<std::string, objc_tasks::Transform> transforms) override;
    std::map<std::string, objc_tasks::Transform> boards(std::vector<std::string> prefixes) override;
    std::string glazedWith(std::shared_ptr<objc_tasks::Taster> taster) override;

   private:
    std::optional<objc_tasks::Tray> storedTray;
    std::optional<objc_tasks::Glaze> storedGlaze;
    std::mutex storedLock;
    objc_tasks::Progress storedReport;
    std::vector<std::thread> storedWorkers;
    std::atomic<bool> storedCrumbsStopped{false};
};

}  // namespace fixture

#endif
