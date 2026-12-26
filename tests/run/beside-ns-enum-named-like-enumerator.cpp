// expect: exit 1
// [basic.scope.scope]/4, [dcl.enum]/12: an unscoped enumeration and one of its enumerators share a name
// (before S31: "redeclaration of 'E'"); the enumerator hides the enumeration ([basic.lookup.general]/4)
enum E { F, E };
int main() { enum E e = E; return e; }
