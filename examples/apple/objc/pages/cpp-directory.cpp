#include "cpp-directory.hpp"

namespace fixture {

objc_pages::UserPage CppDirectory::users(int32_t page) {
    return objc_pages::UserPage({objc_pages::User{1, "Ana"}, objc_pages::User{2, "Bob"}}, 2, page);
}

objc_pages::Page<std::string> CppDirectory::labels() {
    return objc_pages::Page<std::string>({"a", "", "c"}, 3);
}

objc_pages::Pair<objc_pages::Status, objc_pages::User> CppDirectory::pair(objc_pages::Pair<objc_pages::User, objc_pages::Status> left) {
    return {left.second, left.first};
}

objc_pages::Report CppDirectory::report(objc_pages::Report input) {
    return input;
}

// C++ hands the page to the Objective-C shelf and returns what it gives back.
objc_pages::UserPage CppDirectory::flip(std::shared_ptr<objc_pages::Shelf> shelf, objc_pages::UserPage page) {
    return shelf->reverse(std::move(page));
}

}  // namespace fixture

std::shared_ptr<objc_pages::Directory> objc_pages::Directory::create() {
    return std::make_shared<fixture::CppDirectory>();
}
