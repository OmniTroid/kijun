// expect: exit 9
// [class.access.base]/5, [class.access.nest]/1: a protected member type of the base class B, found
// from a class nested in the derived class D, is named in a member of D.
struct B { protected: typedef int T; };
struct D : B {
  struct N { T x; };
  static int f() { N n{9}; return n.x; }
};
int main() { return D::f(); }
