// expect: not in the reference yet
// [basic.scope.scope]/4, [dcl.enum]/2: inside a class, an enumeration and one of its enumerators may
// share a name (GCC and Clang accept this). The reference does not have an enumerator named like a
// member type yet; since S6 declares the enumeration's name at its point of declaration, this case
// reaches that rule.
struct S { enum E { E }; };
int main() { return 0; }
