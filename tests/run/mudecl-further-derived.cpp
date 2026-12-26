// expect: exit 0
// [class.member.lookup]/4: a class E derived from D finds D's using-declarator, which names B1::x
struct B1 { int x = 1; };
struct B2 { int x = 2; };
struct D : B1, B2 { using B1::x; };
struct E : D { int get() { return x; } };
int main() {
  E e;
  if (e.x != 1) return 1;
  e.x = 6;
  return e.get() == 6 ? 0 : 2;
}
