#ifndef OBJC_PAGES_CPP_DIRECTORY_HPP
#define OBJC_PAGES_CPP_DIRECTORY_HPP

#include <polyglue-native.hpp>

#include <memory>
#include <string>

namespace fixture {

// A C++ directory whose generic instances are ordinary C++ template specializations.
class CppDirectory final : public objc_pages::Directory {
   public:
    objc_pages::UserPage users(int32_t page) override;
    objc_pages::Page<std::string> labels() override;
    objc_pages::Pair<objc_pages::Status, objc_pages::User> pair(objc_pages::Pair<objc_pages::User, objc_pages::Status> left) override;
    objc_pages::Report report(objc_pages::Report input) override;
    objc_pages::UserPage flip(std::shared_ptr<objc_pages::Shelf> shelf, objc_pages::UserPage page) override;
};

}  // namespace fixture

#endif
