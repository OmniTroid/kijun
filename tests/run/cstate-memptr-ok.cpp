// expect: exit 0
// [class.cdtor]/1, /3, [expr.mptr.oper]/2 (MODEL.md 14 [I]): pointers to members applied where the
// objects' construction has started and their destruction has not completed stay defined: in a
// constructor through `this` after the member is initialized, to a base class's member through a
// converted value after the bases are constructed, in a destructor's body, and from a member's
// destructor to a member declared before it (destroyed after it).
extern "C" int putchar(int);
struct B { int x; B() : x(2) {} };
struct M { int v; M* other; M(int x) : v(x), other(nullptr) {} ~M(); };
int M::* pv = &M::v;
M::~M() { if (other) putchar('0' + (*other).*pv); }
struct D : B {
  int a, b, c;
  M m1, m2;
  D() : a(3), b(this->*(&D::a) + 1), c(this->*static_cast<int D::*>(&B::x)), m1(5), m2(6) { m2.other = &m1; putchar('0' + this->*(&D::b)); }
  ~D() { putchar('0' + (*this).*(&D::c)); }
};
int main() { { D d; } putchar('\n'); return 0; }
