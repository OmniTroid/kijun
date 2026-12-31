// expect: ill-formed
// [dcl.align]/6: a redeclaration of a constexpr static data member, whose declaration in the class is the definition, with another alignment
struct S { alignas(8) static constexpr int b = 2; };
alignas(16) constexpr int S::b;
int main() { return S::b - 2; }
