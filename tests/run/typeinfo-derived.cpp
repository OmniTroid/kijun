// expect: exit 0
// [exception]/1: a class of the program derived from std::exception or std::bad_cast, without overriding
// what(): the final overrider is the library's ([class.virtual]/2), its destructor overrides the virtual
// destructor ([class.dtor]/13)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
int d = 0;
struct E : std::exception { int v = 7; ~E() { d++; } };
struct F : std::bad_cast { };
int main() {
  try { throw E(); } catch (std::exception& e) { out(e.what()); }
  try { throw F(); } catch (std::bad_cast& e) { out(e.what()); }
  try { throw F(); } catch (std::exception& e) { out(e.what()); }
  E e;
  std::exception& r = e;
  out(r.what());
  return d == 1 && e.v == 7 ? 0 : 1;
}
