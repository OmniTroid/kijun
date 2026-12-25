// expect: exit 6
// [basic.scope.hiding]/1: in a member function body a local variable hides a member type of the class
struct C {
  typedef int T;
  int f() { int T = 2; return T * 3; }
};
int main() { C c; return c.f(); }
