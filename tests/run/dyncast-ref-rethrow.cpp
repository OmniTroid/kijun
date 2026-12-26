// expect: exit 0
// [expr.dynamic.cast]/10, [except.handle]/5, [expr.throw]/3: the exception of a failed cast caught by
// catch (...) and rethrown by throw; with the same exception object, then caught as std::bad_cast
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct A { virtual ~A() {} };
struct B : A { };
int main() {
  A a;
  try {
    try { dynamic_cast<B&>(a); } catch (...) { out("inner"); throw; }
  } catch (std::bad_cast& e) { out(e.what()); }
  return 0;
}
