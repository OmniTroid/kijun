// expect: ill-formed
// [over.match.funcs.general]/9 (S91): an inherited constructor whose first parameter is a reference to the base class is
// no candidate for one argument, so `B(B&&)` does not initialize `S` from a `B` xvalue
struct B { int v = 1; B() {} B(const B& o) : v(o.v) {} B(B&& o) : v(o.v) {} B(int x) : v(x) {} };
struct S : B { using B::B; };
int main() { B bb; S c(static_cast<B&&>(bb)); return c.v - 1; }
