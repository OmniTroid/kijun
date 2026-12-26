// expect: exit 0
// [bad.cast], [bad.typeid], [exception], [except.handle]/3: std::bad_cast and std::bad_typeid thrown and
// caught by their own type, by std::exception (an unambiguous public base class) and by value; what()
// through a reference to the base calls the final overrider ([class.virtual]/2), its string the
// implementation's ([bad.cast]/2, [bad.typeid]/2, [exception]/6: libstdc++'s and libc++'s)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
int main() {
  try { throw std::bad_cast(); } catch (std::bad_cast& e) { out(e.what()); }
  try { throw std::bad_typeid(); } catch (const std::bad_typeid& e) { out(e.what()); }
  try { throw std::bad_cast(); } catch (std::exception& e) { out(e.what()); }
  try { throw std::bad_typeid(); } catch (const std::exception& e) { out(e.what()); }
  try { throw std::bad_cast(); } catch (std::bad_typeid&) { out("no"); } catch (std::bad_cast) { out("by value"); }
  try { throw std::exception(); } catch (std::bad_cast&) { out("no"); } catch (std::exception& e) { out(e.what()); }
  return 0;
}
