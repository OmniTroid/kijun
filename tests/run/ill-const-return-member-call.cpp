// expect: ill-formed
// [expr.call]/15, [expr.type]/2: a member function returning `const S`; was accepted before S39
struct S { int a; const S g() const { return *this; } int f() { return a; } };
int main() { S s{1}; return s.g().f(); }
