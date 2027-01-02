// expect: exit 6
// [expr.prim.id.unqual]/15 (S90): an rvalue reference to a non-volatile object type with automatic storage duration is an
// implicitly movable entity: as the operand of a return statement it is an xvalue, which binds an rvalue reference result
// and, for a class return type, initializes the result by the copy constructor (MODEL.md 14's [I]: no user-declared move
// constructor, the implicit one copying as the copy constructor does)
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) {} S(const S& o) : v(o.v + 1) { putchar(67); } };
int&& g(int&& a) { int&& r = static_cast<int&&>(a); return r; }
int&& p(int&& r) { return r; }
S k() { S&& r = S{1}; return r; }
int main() { int i = 4; return g(static_cast<int&&>(i)) + p(1) + k().v - 1; }
