// expect: not in the reference yet
// [dcl.constexpr]/2: a constexpr constructor, outside the subset
struct S { int a; constexpr S(int x) : a(x) {} };
constexpr S s(1);
int main() { return s.a - 1; }
