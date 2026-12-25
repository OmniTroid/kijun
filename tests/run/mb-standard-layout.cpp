// expect: exit 0
// [class.prop]/2: a class with two empty bases and members of its own is standard-layout, so it is
// pointer-interconvertible with each base class subobject and its first member ([basic.compound]/7);
// static_cast from void* gives the base class subobject ([expr.static.cast]/12)
struct E1 { };
struct E2 { };
struct S : E1, E2 { int i; };
int main() {
  S s;
  s.i = 3;
  void* v = &s;
  E2* p = static_cast<E2*>(v);
  int* q = static_cast<int*>(v);
  if (p != static_cast<E2*>(&s)) return 1;
  return *q - 3;
}
