// expect: ill-formed
// [enum.udecl]/1: a type alias of int designates no enumeration
using I = int;
using enum I;
int main() {}
