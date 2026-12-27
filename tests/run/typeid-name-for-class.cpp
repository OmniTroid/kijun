// expect: exit 0
// [stmt.for]/1, [class.local]/1, [type.info]/8: the names of the type_info objects of classes and an
// enumeration defined in for statements' init-statements, local entities of the function (<local-name>,
// Itanium C++ ABI 5.1.7; MODEL.md 14): Z4mainE1S, Z4mainE1E, Z4mainE1C, Z1giE1T
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
void g(int x) { for (struct T { int a; } t{x}; ;) { out(typeid(t).name()); return; } }
int main() {
  for (struct S { int a; } s{1}; ;) { out(typeid(s).name()); break; }
  for (enum E { a } e = a; ;) { out(typeid(e).name()); break; }
  for (const struct C { int a; } c{1}; ;) { out(typeid(c).name()); break; }
  g(1);
  return 0;
}
