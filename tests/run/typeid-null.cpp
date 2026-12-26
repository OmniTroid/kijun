// expect: exit 1
// [expr.typeid]/3: a possibly-parenthesized `*e` whose operand is the null pointer value throws an exception
// of a type that would match a handler of type std::bad_typeid: caught as std::bad_typeid, as std::exception
// and by `...`; the operand of `*` is evaluated once
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct A { virtual ~A() {} };
int k = 0;
A* f() { k++; return nullptr; }
int main() {
  A* p = nullptr;
  try { typeid(*p); out("no"); } catch (std::bad_typeid& e) { out(e.what()); }
  try { typeid((*p)); out("no"); } catch (std::exception& e) { out(e.what()); }
  try { typeid(*p); out("no"); } catch (const std::bad_typeid) { out("by value"); }
  try { typeid(*f()); out("no"); } catch (...) { out("..."); }
  try { out(typeid(*p).name()); } catch (int) { out("no"); } catch (std::bad_cast&) { out("no"); } catch (std::bad_typeid&) { out("second"); }
  return k;
}
