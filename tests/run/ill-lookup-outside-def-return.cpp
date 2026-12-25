// expect: ill-formed
// [basic.scope.class]/1, [basic.lookup.unqual]: the return type of a member function defined outside
// its class precedes the declarator-id, so a member type is not found there unqualified
struct C { typedef int T; T f(); };
T C::f() { return 1; }
int main() { return 0; }
