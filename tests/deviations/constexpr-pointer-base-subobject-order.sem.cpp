// expect: ill-formed
// [expr.rel]/4, /5: members of two base class subobjects are not members of one object compared by their order of
// declaration, so neither pointer is required to compare greater and the result is unspecified, not a constant
// expression ([expr.const.core]/2). GCC accepts it (catalogue entry constexpr-pointer-base-subobject-order).
struct A { int x; };
struct B { int y; };
struct D : A, B { int z; };
D d;
static_assert(&d.x < &d.y);
int main() { return 0; }
