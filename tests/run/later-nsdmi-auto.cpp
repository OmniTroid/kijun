// expect: not in the reference yet
// [class.static.data]/4, [dcl.constexpr]: a static constexpr data member
struct S { static constexpr int k = 3; };
int main() { return S::k; }
