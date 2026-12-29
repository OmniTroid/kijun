// expect: ill-formed
// [expr.prim.id.unqual]/15, [stmt.return]/2, [over.match.ctor]: the returned object is copy-initialized from the xvalue
// `s`, and the only copy constructor takes `S&`, which does not bind to an xvalue
struct S { S() {} S(S&) {} };
S f() { S s; return s; }
int main() { f(); return 0; }
