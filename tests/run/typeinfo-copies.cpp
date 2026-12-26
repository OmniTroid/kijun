// expect: exit 0
// [exception]/2, /3: the copy constructors and copy assignment operators of std::exception, std::bad_cast
// and std::bad_typeid; a std::exception initialized or assigned from a derived object is a std::exception
// ([class.copy.ctor], [class.copy.assign]); what() through a base reference calls the final overrider
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
int main() {
  std::bad_cast a;
  std::bad_cast b = a;
  b = a;
  std::exception e;
  e = a;
  out(e.what());
  std::exception& r = b;
  out(r.what());
  std::exception f = b;
  out(f.what());
  const std::exception& c = std::bad_typeid();
  out(c.what());
  std::bad_typeid t;
  std::bad_typeid u(t);
  u = t;
  out(u.what());
  return 0;
}
