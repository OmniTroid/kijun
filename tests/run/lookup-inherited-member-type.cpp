// expect: exit 8
// [class.member.lookup]/4: a member type of a base class is found in the scope of the derived class,
// in member declarations, default member initializers and member function bodies
struct A { typedef int T; enum K { k = 3 }; };
struct B : A {
  T x = k;
  K e = k;
  int f() { T y = 2; return y + x + e; }
};
int main() { B b; return b.f(); }
