// expect: not in the reference yet
// [except.spec]/5: an override of what() needs a noexcept-specifier, which a program cannot write yet
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct E : std::exception { const char* what() const noexcept override { return "E"; } };
int main() { try { throw E(); } catch (std::exception& e) { out(e.what()); } return 0; }
