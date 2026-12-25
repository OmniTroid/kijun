// expect: exit 15
// Explicit constructors are used in direct-initialization only ([class.conv.ctor]/2,
// [over.match.ctor]/1, [over.match.list]/1); default-initialization of a member is not
// copy-list-initialization
struct E { int v; explicit E() : v(1) {} explicit E(int x) : v(x) {} };
struct A { E e; int k; };
int main() {
  int r = 0;
  E a;
  E b{};
  E c(2);
  E d{3};
  if (a.v + b.v + c.v + d.v == 7) r += 1;
  if (E(4).v == 4 && E{5}.v == 5 && static_cast<E>(6).v == 6) r += 2;
  A x;
  if (x.e.v == 1) r += 4;
  E e = E(7);
  if (e.v == 7) r += 8;
  return r;
}
