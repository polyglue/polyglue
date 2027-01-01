#ifndef OBJC_PAGES_CPP_DIRECTORY_HPP
#define OBJC_PAGES_CPP_DIRECTORY_HPP

#include <pages/Directory.hpp>
#include <pages/Page.hpp>
#include <pages/Pair.hpp>
#include <pages/Report.hpp>
#include <pages/Shelf.hpp>
#include <pages/Status.hpp>
#include <pages/UserPage.hpp>
#include <pages/User.hpp>

#include <memory>
#include <string>

namespace fixture {

// A C++ directory whose generic instances are ordinary C++ template specializations.
class CppDirectory final : public pages::Directory {
   public:
    pages::UserPage users(int32_t page) override;
    pages::Page<std::string> labels() override;
    pages::Pair<pages::Status, pages::User> pair(pages::Pair<pages::User, pages::Status> left) override;
    pages::Report report(pages::Report input) override;
    pages::UserPage flip(std::shared_ptr<pages::Shelf> shelf, pages::UserPage page) override;
};

}  // namespace fixture

#endif
