// expect: ill-formed
// [namespace.udecl]/10: the variable a using-declarator of the block names and a member of an anonymous
// union of its name declared after it
namespace M { int a; }
int main() { using M::a; union { int a; }; return 0; }
