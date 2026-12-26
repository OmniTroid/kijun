// expect: exit 0
// [enum.udecl]/1, [basic.lookup.general]/4: the data member S::E does not hide the member enumeration S::E from
// the type-only qualified lookup ([class.qual]/1)
struct S { enum class E { a = 3 }; int E; };
using enum S::E;
int main() { return (int)a == 3 ? 0 : 1; }
