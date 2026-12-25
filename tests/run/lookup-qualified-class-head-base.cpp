// expect: exit 5
// [class.pre]/3, [basic.scope.class]/1: after a qualified class-head-name A::C the base-clause is in
// the scope of A, so B is A's member class.
struct B { int z; };
struct A {
  struct B { int y; };
  struct C;
};
struct A::C : B { int w; };
int main() { A::C c{{5}, 1}; return c.y; }
