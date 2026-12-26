// expect: exit 0
// [enum.udecl]/3: a class with a using-enum-declaration is an aggregate ([dcl.init.aggr]/1: a
// using-declaration is no member)
enum class E { x = 3 };
struct S { using enum E; int x2; };
int main() { S s = { .x2 = (int)S::x }; return s.x2 == 3 ? 0 : 1; }
