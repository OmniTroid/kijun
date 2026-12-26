// expect: ill-formed
// [enum.udecl]/1: a type alias of a class designates no enumeration
struct C {};
using A = C;
using enum A;
int main() {}
