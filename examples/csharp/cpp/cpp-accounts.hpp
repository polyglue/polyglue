#ifndef LEDGER_CPP_ACCOUNTS_HPP
#define LEDGER_CPP_ACCOUNTS_HPP

#include <cstdint>
#include <ledger/Drawer.hpp>
#include <ledger/Loan.hpp>
#include <ledger/Savings.hpp>
#include <ledger/Till.hpp>
#include <string>

namespace app::ledger {

// A loan C++ opens. C# receives it as an account and casts it to the loan class.
class CppLoan final : public Loan {
   public:
    std::string name() override { return "loan"; }
    int64_t owed() override { return 500; }
};

// A savings account C++ opens, which doubles what it earns.
class CppSavings final : public Savings {
   public:
    std::string name() override { return "cpp savings"; }
    std::string name(bool formal) override { return formal ? "cpp savings account" : name(); }
    int64_t earn(int64_t cents) override { return cents * 2; }
};

// A drawer that holds a fixed number of notes.
class CppDrawer final : public Drawer {
   public:
    explicit CppDrawer(int32_t notes) : storedNotes(notes) {}

    int32_t count() override { return storedNotes; }

   private:
    int32_t storedNotes;
};

// A till, which counts its drawer and also opens.
class CppTill final : public Till {
   public:
    int32_t count() override { return 3; }
    std::string open() override { return "open"; }
};

}  // namespace app::ledger

#endif
