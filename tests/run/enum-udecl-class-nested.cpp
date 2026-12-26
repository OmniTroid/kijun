// expect: exit 0
// [enum.udecl]/3 with [basic.lookup.unqual]: a nested class's member function finds the enclosing class's
// enumerators
enum class E { x = 3 };
struct S { using enum E; struct T { int f() { return (int)x; } }; };
int main() { S::T t; return t.f() == 3 ? 0 : 1; }
