#ifndef COURIER_CPP_PACKER_HPP
#define COURIER_CPP_PACKER_HPP

#include <courier/Packer.hpp>
#include <courier/Progress.hpp>
#include <courier/Sorter.hpp>

#include <cstdint>
#include <memory>
#include <string>

namespace app::courier {

// Calls the Dart functions it receives within their declared lifetimes, keeps only the retained one, and drives a Dart sorter with C++ lambdas.
class CppPacker final : public Packer {
   public:
    int32_t pack(int32_t count, Progress progress) override;
    void keep(Progress progress) override;
    bool fire(int32_t done) override;
    void forget() override;
    void escape(Progress progress) override;
    int32_t stale() override;
    std::string check(std::shared_ptr<Sorter> sorter) override;

   private:
    Progress storedKept;
    Progress storedEscaped;
};

}  // namespace app::courier

#endif
