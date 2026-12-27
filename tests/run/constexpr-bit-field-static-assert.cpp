// expect: exit 0
// [class.bit]/4, [dcl.pre]/12: the bit-fields of a constexpr object read in constant expressions: values that fit
// compare equal to the values stored; `bool`, enumeration bit-fields of an enumeration with a fixed underlying type and
// without one ([dcl.enum]/8: 2 bits hold every value of `E2`), signed and unsigned (S49; before, not in the reference
// yet)
enum E : unsigned char { x = 1, y = 6 };
enum E2 { e0, e1, e2, e3 };
struct S { unsigned b : 3; bool f : 1; E e : 3; int s : 4; E2 g : 2; long l : 40; };
constexpr S s{5, true, y, -7, e3, -1099511627};
static_assert(s.b == 5 && s.f && s.e == y && s.s == -7 && s.g == e3 && s.l == -1099511627);
static_assert(!S{}.f && S{}.b == 0);
int main() { return s.b == 5 && s.g == e3 ? 0 : 1; }
