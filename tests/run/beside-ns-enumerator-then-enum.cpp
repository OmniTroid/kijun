// expect: exit 1
// [basic.scope.scope]/4: an enumeration after an enumerator of its name (before S31: "redeclaration of
// 'E'"); the enumerator hides it ([basic.lookup.general]/4)
enum { E = 1 };
enum E { a };
int main() { enum E e = a; return E + (int)e; }
