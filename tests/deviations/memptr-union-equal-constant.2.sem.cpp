// expect: exit 1
// [expr.eq]/5 for members of an anonymous union member, in the initializer of a static const data
// member, a constant expression ([class.static.data]/4)
struct S { union { int a; int b; }; static const bool same = &S::a == &S::b; };
int main() { return S::same; }
