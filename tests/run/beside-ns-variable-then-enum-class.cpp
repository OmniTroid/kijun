// expect: exit 4
// [basic.scope.scope]/4, [basic.lookup.general]/4: a scoped enumeration after a variable of its name;
// `E::b` finds the enumeration, a name before `::` considering only types ([basic.lookup.qual.general]/1)
int E = 3;
enum class E { a, b };
int main() { enum E e = E::b; return E + (int)e; }
