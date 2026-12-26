// expect: exit 0
// [class.inhctor.init]/1 for objects of static and automatic storage duration, a block variable with static storage
// duration, the elements of an array copy-initialized from ints by the converting inherited constructor, a
// temporary, and a member of another class initialized by a mem-initializer
extern "C" int putchar(int);
struct B { int v; B(int x) : v(x) { putchar('0' + x); } ~B() { putchar('~'); } };
struct D : B { using B::B; };
D g(1);
int f() { static D s(2); return s.v; }
struct H { D d; H() : d(7) { } };
int main() {
  D a[2] = {3, 4};
  int t = D(5).v;
  H h;
  putchar('\n');
  return g.v + f() + a[0].v + a[1].v + t + h.d.v - 22;
}
