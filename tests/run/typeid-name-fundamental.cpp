// expect: exit 0
// [expr.typeid]/1, /6, /7, [type.info]: name() of the type_info objects of the fundamental types, the Itanium
// C++ ABI's mangled names (a policy entry of DESIGN.md component 12), as Clang and GCC give them; cv-qualifiers
// and references dropped
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
int main() {
  out(typeid(void).name()); out(typeid(bool).name()); out(typeid(char).name()); out(typeid(signed char).name());
  out(typeid(unsigned char).name()); out(typeid(short).name()); out(typeid(unsigned short).name()); out(typeid(int).name());
  out(typeid(unsigned).name()); out(typeid(long).name()); out(typeid(unsigned long).name()); out(typeid(long long).name());
  out(typeid(unsigned long long).name()); out(typeid(float).name()); out(typeid(double).name()); out(typeid(long double).name());
  out(typeid(wchar_t).name()); out(typeid(char8_t).name()); out(typeid(char16_t).name()); out(typeid(char32_t).name());
  out(typeid(const int).name()); out(typeid(int&).name()); out(typeid(const unsigned char&).name());
  return 0;
}
