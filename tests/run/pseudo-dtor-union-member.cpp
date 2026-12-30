// expect: exit 23
// [expr.call]/4, [basic.life]/2, [class.union.general]/5 (S61): a pseudo-destructor call ends the lifetime of the active member
// of a union, which then has none; an assignment to a member, the same or another, makes it active again
using I = int;
union U { int i; int j; };
int main() {
  U u;
  u.i = 1;
  u.i.~I();
  u.j = 2;
  int r = u.j;
  u.j.~I();
  u.i = 3;
  return r * 10 + u.i;
}
