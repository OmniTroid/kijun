// expect: exit 15
// [class.base.init]/9: in a constructor of a union, a variant member with a default member
// initializer is initialized from it only if no other variant member is designated by a
// mem-initializer-id, so `f()` is not called; a variant member without one is not initialized,
// even of a class type with a user-provided default constructor (A() does not run), nor a const
// one, which is not default-initialized ([dcl.init.general]/7 does not apply); a member of an
// anonymous union member of a union is a variant member of that union ([class.union.anon]/4)
extern "C" int putchar(int);
int f() { putchar('f'); return 1; }
struct A { int x; A() : x(2) { putchar('A'); } };
union U { int a = f(); char b; U() : b(2) {} };
union V { A a; int b; const int c; V() : b(3) {} };
union W { A a; int b; W() {} };
union X { union { int p; int q = f(); }; int r; X() : r(4) {} X(int) {} };
int main() {
  U u;
  V v;
  W w;
  w.b = 5;
  X x1;
  X x2(0);
  putchar('\n');
  return u.b + v.b + w.b + x1.r + x2.q;
}
