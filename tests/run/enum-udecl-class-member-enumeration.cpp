// expect: exit 0
// [enum.udecl]/2: in a class, an enumerator it names in the initializer of a later member enumeration's
// enumerator, a constant expression
enum class E { a = 2 };
struct S { using enum E; enum F { b = (int)a + 1 }; };
int main() { return S::b == 3 ? 0 : 1; }
