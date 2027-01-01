#ifndef SERVICES_CPP_TRANSLATOR_HPP
#define SERVICES_CPP_TRANSLATOR_HPP

#include <map>
#include <services/Translator.hpp>
#include <string>
#include <utility>

namespace services::example {

class CppTranslator final : public Translator {
   public:
    std::string translate(std::string text, std::string language) override {
        const auto found = phrases.find({text, language});

        if (found == phrases.end()) {
            throw polyglue::RuntimeError(polyglue::Status::InvalidArgument);
        }

        return found->second;
    }

   private:
    const std::map<std::pair<std::string, std::string>, std::string> phrases{
        {{"hello", "pt"}, "olá"},
        {{"hello", "es"}, "hola"},
        {{"thank you", "pt"}, "obrigado"},
    };
};

}  // namespace services::example

#endif
