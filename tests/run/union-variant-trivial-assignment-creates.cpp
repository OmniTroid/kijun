// expect: exit 3
// [class.union.general]/5, [basic.life]/2 (S60): a member of a class type with a trivial default constructor and a trivial
// assignment operator but a user-provided destructor is created by an assignment; the union's destructor destroys it not
extern "C" int putchar(int);
struct T { int v; ~T() { putchar('~'); } };
union U { T t; int i; U() : i(0) {} ~U() {} };
int main() {
  U u;
  u.t = T{3};
  return u.t.v;
}
