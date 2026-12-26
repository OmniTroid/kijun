// expect: exit 0
// [enum.udecl]/3, [class.mem.general]/10: a default member initializer and a member function body before the
// using-enum-declaration are complete-class contexts, where the class search finds its using-declarators
enum class E { x = 3 };
struct S { int v = (int)x; int f() { return (int)x; } using enum E; };
int main() { S s; return s.v + s.f() == 6 ? 0 : 1; }
