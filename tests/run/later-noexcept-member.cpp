// expect: not in the reference yet
// [except.spec]: a noexcept-specifier on a member function
struct S { int f() const noexcept { return 2; } };
int main() { S s; return s.f(); }
