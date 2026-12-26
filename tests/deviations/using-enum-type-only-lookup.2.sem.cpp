// expect: exit 0
// [enum.udecl]/1, [basic.lookup.general]/4: a function of the enumeration's name does not hide it from
// type-only lookup
enum class E { a = 3 };
int E();
using enum E;
int main() { return (int)a == 3 ? 0 : 1; }
