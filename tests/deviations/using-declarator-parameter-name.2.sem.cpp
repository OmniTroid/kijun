// expect: exit 0
// [basic.scope.block]/2, [basic.scope.scope]/4, [enum.udecl]/2: the using-declarators of a using-enum-declaration
// in the outermost block of a function body do not correspond to the parameter a: they hide it
enum class E { a = 1 };
int f(int a) { using enum E; return (int)a; }
int main() { return f(5) == 1 ? 0 : 1; }
