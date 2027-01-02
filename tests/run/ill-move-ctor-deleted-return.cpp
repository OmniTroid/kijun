// expect: ill-formed
// [class.copy.elision]/3, [expr.prim.id.unqual]/15, [stmt.return]/2 (S91): a returned local is move-eligible, an xvalue, so
// the copy-initialization of the result selects the deleted move constructor, even where the copy is elided
struct S { int v = 1; S() {} S(const S&) {} S(S&&) = delete; };
S f() { S s; return s; }
int main() { return f().v - 1; }
