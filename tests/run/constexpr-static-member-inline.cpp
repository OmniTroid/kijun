// expect: exit 3
// [class.static.data]/4, [dcl.constexpr]/1: a static constexpr data member, implicitly inline, its declaration
// in the class its definition (not in the reference before S40)
struct S { static constexpr int k = 3; };
int main() { return S::k; }
