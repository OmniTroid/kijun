// expect: ill-formed
// [namespace.udecl]/7: a member type is a class member other than an enumerator
struct X { struct In { }; };
using X::In;
int main() { return 0; }
