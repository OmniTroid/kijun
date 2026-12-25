// expect: ill-formed
// [stmt.return]/6: the returned reference binds to a subobject of a temporary
struct S { int x; }; S f() { return {1}; } const int& g() { return f().x; } int main() { return g(); }
