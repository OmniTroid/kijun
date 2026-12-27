// [dcl.type.cv]/4, [expr.const.core]/2: the trivial copy assignment operator of S copies the cells of `t` into the
// const object `s`, a modification of a const object during its lifetime: undefined, so not a constant expression
struct S { int a; };
constexpr int f() { const S s{1}; S t{2}; const_cast<S&>(s) = t; return s.a; }
static_assert(f() == 2);
int main() { return 0; }
