// expect: exit 12
// [class.member.lookup]/3, /4, [class.pre]/2: the scope of D declares its injected-class-name, so a
// search in it finds D itself, and the member type D of its base class B is not considered.
struct B { typedef int D; };
struct D : B {
  int a[3];
  static int size() { return sizeof(D); }
};
int main() { return D::size(); }
