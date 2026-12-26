// expect: exit 0
// [namespace.udecl]/2, /13, [class.inhctor.init]/1: D inherits B(int); direct-initialization, copy-initialization
// by the non-explicit converting constructor ([over.match.copy]), and list-initialization of a class that is not an
// aggregate because it has inherited constructors ([dcl.init.aggr]/1, [dcl.init.list]/3.7)
struct B { int v; B(int x) : v(x) { } };
struct D : B { using B::B; };
int main() {
  D a(3);
  D b = 4;
  D c{5};
  D d = {6};
  return a.v == 3 && b.v == 4 && c.v == 5 && d.v == 6 ? 0 : 1;
}
