// expect: ill-formed
// [namespace.udecl]/8, [enum.udecl]/2: as probe 1 in the other order
enum class E { a = 1 };
struct S { using E::a; using enum E; };
int main() {}
