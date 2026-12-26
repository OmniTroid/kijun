// expect: exit 0
// [expr.dynamic.cast]/10: a failed cast to a reference type throws an exception of a type that would match
// a handler of type std::bad_cast: caught as std::bad_cast, std::exception and by value; the reference is
// never bound
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct A { virtual ~A() {} };
struct B : A { };
struct C : A { };
int main() {
  C c;
  A& a = c;
  try { B& b = dynamic_cast<B&>(a); out(&b ? "no" : "no"); } catch (std::bad_cast& e) { out(e.what()); }
  try { dynamic_cast<B&>(a); out("no"); } catch (std::exception& e) { out(e.what()); }
  try { dynamic_cast<const B&>(a); out("no"); } catch (const std::bad_cast) { out("by value"); }
  try { dynamic_cast<B&>(a); } catch (int) { out("no"); } catch (std::bad_cast&) { out("second handler"); }
  return 0;
}
