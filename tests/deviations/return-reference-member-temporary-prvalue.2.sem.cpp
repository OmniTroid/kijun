// expect: ill-formed
// [stmt.return]/6: the returned object initialized by the operand of a prvalue conditional whose reference member binds
// a temporary expression (S44)
struct M { int v; };
struct T { const M& m; };
int g = 1;
T f() { return g ? T{M{1}} : T{M{2}}; }
int main() { return 0; }
