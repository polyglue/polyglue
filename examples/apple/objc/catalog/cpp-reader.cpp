#include "cpp-reader.hpp"

int32_t objc_catalog::fixture::CppReader::read(Book book) {
    return storedWeight * static_cast<int32_t>(book.title.size());
}
