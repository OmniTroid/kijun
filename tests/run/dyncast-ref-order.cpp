// expect: exit 0
// expect rtl: exit 0
// [expr.dynamic.cast]/10 with [expr.call]/8: the parameters of a call are initialized in an order the draft
// leaves open; a failed cast among them throws before the call, after the other one or not
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct A { virtual ~A() {} };
struct B : A { };
int n = 0;
int g(int x) { n = n * 10 + x; return x; }
int h(int, B&) { return 0; }
int main() {
  A a;
  try { h(g(1), dynamic_cast<B&>(a)); } catch (std::bad_cast&) { putchar('0' + n); putchar('\n'); }
  return 0;
}
