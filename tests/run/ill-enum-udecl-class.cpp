// expect: ill-formed
// [enum.udecl]/1: the using-enum-declarator designates a class, not an enumeration
struct C {};
using enum C;
int main() {}
