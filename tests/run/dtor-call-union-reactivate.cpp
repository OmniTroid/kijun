// expect: exit 34
// [class.dtor]/16, /18, [class.union.general]/5, /6 (S61): an explicit destructor call ends the lifetime of a variant member
// of class type, its union then without an active member; an assignment makes another member active, in a union and in an
// anonymous union member of a class; the destructor of the union and of the class destroy no variant member
extern "C" int putchar(int);
struct S { int v; S() : v(7) { putchar('S'); } ~S() { putchar('~'); } };
union U { S s; int i; U() : s() {} ~U() { putchar('u'); } };
struct X { union { S t; int j; }; int k; X() : t(), k(4) {} ~X() { putchar('x'); } };
int main() {
  int r;
  {
    U u;
    u.s.~S();
    u.i = 3;
    X x;
    x.t.~S();
    x.j = x.k;
    r = u.i * 10 + x.j;
  }
  return r;
}
