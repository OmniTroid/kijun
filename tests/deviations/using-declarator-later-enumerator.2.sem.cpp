// expect: ill-formed
// [namespace.udecl]/10 [I], [enum.udecl]/2: as probe 1 with a using-enum-declaration
enum class E { a };
using enum E;
enum G { a };
int main() {}
