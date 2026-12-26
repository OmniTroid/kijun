// expect: exit 3
// [enum.udecl]/2: a using-enum-declaration in the outermost block of a function body, of a scoped enumeration
// (until S35 `later-enum-using.cpp`, which stopped as "a using-enum-declaration")
enum class E { a = 3 };
int main() { using enum E; return (int)a; }
