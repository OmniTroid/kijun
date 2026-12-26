// expect: ill-formed
// [dcl.type.simple]: a namespace alias is not a type
namespace A { int x; }
namespace B = A;
int main() { B b; return 0; }
