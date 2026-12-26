// expect: exit 0
// [enum.udecl]/2, [dcl.pre]/1: a using-enum-declaration is a block-declaration: in a nested block and in the
// outermost block of a function body
enum class E { a = 1, b = 2 };
int f() { { using enum E; return (int)a; } }
int main() { using enum E; return (int)b + f() == 3 ? 0 : 1; }
