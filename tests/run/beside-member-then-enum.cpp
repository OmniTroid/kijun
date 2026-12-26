// expect: exit 4
// [basic.scope.scope]/4: in a class, a member enumeration after a data member of its name (before S31:
// "redeclaration of 'E'"); the data member hides it in the class search ([basic.lookup.general]/4,
// [class.member.lookup]/3), and `enum S::E` finds it ([basic.lookup.elab]/2)
struct S { int E; enum E { a, b }; };
int main() { S s{3}; enum S::E e = S::b; return s.E + e; }
