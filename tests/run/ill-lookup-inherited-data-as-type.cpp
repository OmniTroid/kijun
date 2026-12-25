// expect: ill-formed
// [class.member.lookup]/4, [dcl.type.simple]: a data member inherited from the base class is not a
// type-name
struct A { int N; };
struct B : A { N x; };
int main() { return 0; }
