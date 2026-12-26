// expect: ill-formed
// [except.spec]/5: E::what() overrides std::exception::what(), which has a non-throwing exception
// specification, and has a potentially-throwing one (/4: no noexcept-specifier)
#include <typeinfo>
struct E : std::exception { const char* what() const override { return "E"; } };
int main() { return 0; }
