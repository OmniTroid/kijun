// expect: exit 0
// [expr.dynamic.cast]/10, [using.headers]/3: a program that never includes <typeinfo> refers to no entity
// of it; a failed cast still throws the implementation's std::bad_cast, caught by catch (...)
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct A { virtual ~A() {} };
struct B : A { };
struct C : A { };
int main() {
  C c;
  A& a = c;
  try { dynamic_cast<B&>(a); out("no"); } catch (...) { out("caught"); }
  C& r = dynamic_cast<C&>(a);
  return &r == &c ? 0 : 1;
}
