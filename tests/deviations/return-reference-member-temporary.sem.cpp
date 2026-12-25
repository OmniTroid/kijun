// expect: ill-formed
// [stmt.return]/6: a constituent reference of the returned object binds to a temporary
struct S { const int& r; }; S f() { return {5}; } int main() { return sizeof(f()); }
