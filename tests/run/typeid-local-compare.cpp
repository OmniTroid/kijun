// expect: exit 0
// [class.local]/1, [expr.typeid]/1, [type.info]/2 to /7: a local class and a class of the global
// namespace of one name are different types, so their type_info objects compare unequal, before is
// irreflexive and asymmetric between them, and each one's hash_code is its own; == and != on a local class
// with itself and through a reference (one object per type, MODEL.md 14)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct A {};
int f() { struct A { int x; }; const std::type_info& l = typeid(A); const std::type_info& g = typeid(::A);
  int r = 0;
  if (l == g) r |= 1; if (!(l != g)) r |= 2; if (!(l == typeid(A))) r |= 4; if (l.before(l)) r |= 8;
  if (l.before(g) == g.before(l)) r |= 16; if (l.hash_code() != typeid(A).hash_code()) r |= 32;
  if (&l != &typeid(const A&)) r |= 64;
  out(l.name()); out(g.name());
  return r; }
int main() { return f(); }
