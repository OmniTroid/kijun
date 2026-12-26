// expect: exit 1
// [basic.scope.scope]/4, [dcl.enum]/12: inside a class, an enumeration and one of its enumerators may share a
// name (GCC and Clang accept this); the enumerator hides the enumeration in the class search
// ([basic.lookup.general]/4), `enum S::E` finds the enumeration, a default member initializer names the
// other enumerator
struct S { enum E { E, F }; enum E g = F; };
int main() { S s; enum S::E e = S::E; return e + s.g; }
