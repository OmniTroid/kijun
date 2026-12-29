// expect: not in the reference yet
// [dcl.constexpr]/2, /6, [basic.types.general]/9: a constexpr constructor that is not a copy constructor makes the class
// literal (S51; before, the constructor stopped); the constant evaluation of its call is not in the reference yet; S52: the constant mode stops at the class result (slice 3)
struct S { int a; constexpr S(int x) : a(x) {} };
constexpr S s(1);
int main() { return s.a - 1; }
