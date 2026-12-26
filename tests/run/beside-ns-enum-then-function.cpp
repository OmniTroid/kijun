// expect: exit 4
// [basic.scope.scope]/4, /6: a function and an enumeration of its name do not correspond (before S31:
// "'E' redeclared as a function"); the function hides the enumeration ([basic.lookup.general]/4)
enum E { a, b };
int E() { return 3; }
int main() { enum E e = b; return E() + e; }
