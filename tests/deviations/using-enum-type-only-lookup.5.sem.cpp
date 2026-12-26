// expect: exit 0
// [enum.udecl]/1, [basic.lookup.general]/4: in the class, the data member E declared after the member
// enumeration E does not hide it from the type-only lookup
struct S { enum class E { x = 3 }; int E; using enum E; };
int main() { return (int)S::x == 3 ? 0 : 1; }
