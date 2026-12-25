// expect: exit 15
// [basic.link]/8: a class and an enumeration of one name in different target scopes are different
// entities: a block-scope enumeration hides a class of namespace scope, a class of a block scope an
// enumeration, and a member class `A::B` an enumeration `B` of namespace scope
struct S { int s; };
enum E { e1 = 1 };
struct A { struct B; };
enum B { b1 = 2 };
struct A::B { int z; };
int f() { enum S { s1 = 4 }; return s1; }
int main() {
  int r = 0;
  if (f() == 4) r += 1;
  struct E { int x; };
  E e = {2};
  if (e.x == 2) r += 2;
  A::B ab = {b1};
  if (ab.z == 2) r += 4;
  S s = {e1};
  if (s.s == 1) r += 8;
  return r;
}
