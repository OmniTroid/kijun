// expect: ill-formed
// [stmt.return]/6: the returned object is initialized by an aggregate prvalue whose reference member binds a temporary
// expression, a constituent reference of the returned object (S44)
struct M { int v; };
struct T { const M& m; };
T f() { return T{M{1}}; }
int main() { return 0; }
