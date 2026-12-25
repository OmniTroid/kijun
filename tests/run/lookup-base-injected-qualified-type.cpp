// expect: exit 6
// [class.qual]/1, [class.pre]/2: D::B names the injected-class-name of the base class B, a member of
// D, and D::B::T its member type.
struct B { typedef int T; };
struct D : B {};
int main() { D::B::T x = 6; return x; }
