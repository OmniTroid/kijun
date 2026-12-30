// expect: exit 1
// [class.dtor]/16 (S61): line 2 of the example, `B_ptr->~B();` calls D's destructor: unqualified, a virtual call of the final overrider ([expr.call]/2). `D` is a variant member of a union
// with a user-provided constructor and destructor, so no implicit destruction follows; then another member is made
// active by assignment ([class.union.general]/5)
extern "C" int putchar(int);
struct B { virtual ~B() { putchar('b'); } };
struct D : B { ~D() { putchar('d'); } };
union U { D d; int i; U() : d() {} ~U() {} };
typedef B B_alias;
int main() {
  U u;
  B* B_ptr = &u.d;
  B_ptr->~B();
  putchar('|');
  u.i = 1;
  return u.i;
}
