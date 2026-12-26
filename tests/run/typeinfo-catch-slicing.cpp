// expect: exit 0
// [except.handle]/15: a handler of type std::exception is copy-initialized from the std::exception base
// class subobject of the exception object: its what() is std::exception's ([dcl.init.general]/16.6.2)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
int main() {
  try { throw std::bad_cast(); } catch (std::exception e) { out(e.what()); }
  try { throw std::bad_typeid(); } catch (const std::exception e) { out(e.what()); }
  return 0;
}
