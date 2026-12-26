// expect: ill-formed
// [namespace.udecl]/10: two classes A::S and B::S, named by two using-declarations of one scope,
// correspond and are different entities
namespace A { struct S { }; }
namespace B { struct S { }; }
using A::S;
using B::S;
int main() { return 0; }
