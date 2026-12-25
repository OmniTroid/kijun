// expect: ill-formed
// [expr.const.core]/2: an equality operator whose result is unspecified ([expr.eq]/5: members of two
// classes neither a base class of the other) is not a core constant expression; the first example of
// [expr.eq]/5
struct A {};
struct B : A { int x; };
struct C : A { int x; };
typedef int A::* PA;
enum { E = (PA)&B::x == (PA)&C::x };
int main() { return E; }
