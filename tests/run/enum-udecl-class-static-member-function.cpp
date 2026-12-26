// expect: exit 0
// [enum.udecl]/3: the enumerators in a static member function, with no object ([expr.prim.id.general])
enum class E { x = 3 };
struct S { using enum E; static int f() { return (int)x; } };
int main() { return S::f() == 3 ? 0 : 1; }
