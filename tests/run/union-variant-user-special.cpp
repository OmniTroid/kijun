// expect: exit 7
// [class.union.general]/2, [class.dtor]/8, /13, [basic.life]/1, /5 (S60): a union member of a class type with user-provided
// special members, constructed by a mem-initializer; making another member active ends its lifetime without its destructor,
// and the union's user-provided destructor destroys no variant member, so `~` is never printed
extern "C" int putchar(int);
struct S { S() : v(7) { putchar('S'); } S(const S&) : v(1) { putchar('c'); } ~S() { putchar('~'); } int v; };
union U { S s; int i; U() : s() {} ~U() { putchar('u'); } };
int main() {
  int r;
  {
    U u;
    r = u.s.v;
    u.i = 3;
    r = r * 10 + u.i;
  }
  return r == 73 ? 7 : 1;
}
