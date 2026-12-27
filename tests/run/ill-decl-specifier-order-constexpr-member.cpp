// expect: ill-formed
// [dcl.constexpr]/1: constexpr on a non-static data member, after a type name
struct S { int a; };
struct C { S constexpr m{1}; };
int main() { return 0; }
