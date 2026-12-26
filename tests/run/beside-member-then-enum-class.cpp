// expect: exit 4
// [basic.scope.scope]/4: a scoped member enumeration after a data member of its name (before S31:
// "redeclaration of 'E'"); `S::E::b` finds the enumeration ([basic.lookup.qual.general]/1)
struct S { int E; enum class E { a, b }; };
int main() { S s{3}; enum S::E e = S::E::b; return s.E + (int)e; }
