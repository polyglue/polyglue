#include "cpp-reader.hpp"

int32_t catalog::fixture::CppReader::read(Book book) {
    return storedWeight * static_cast<int32_t>(book.title.size());
}
