// expect: exit 0
// [expr.dynamic.cast]/10, [using.headers]/3: <typeinfo> included after the function with the cast; the
// handlers of type std::bad_cast and std::exception after the include match the exception it throws
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct A { virtual ~A() {} };
struct B : A { };
void f(A& a) { dynamic_cast<B&>(a); }
#include <typeinfo>
int main() {
  A a;
  try { f(a); out("no"); } catch (std::bad_cast& e) { out(e.what()); }
  try { f(a); } catch (std::exception& e) { out(e.what()); }
  return 0;
}
