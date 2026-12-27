// expect: not in the reference yet
// [dcl.constexpr]/2: a constexpr member function
struct S { constexpr int f() const { return 1; } };
int main() { return S().f() - 1; }
