// expect: ill-formed
// [basic.scope.scope]/4, /6, [class.union.anon]/1: a member class and a member of an anonymous union of
// its name correspond ("non-static data member other than of an anonymous union") and denote different
// entities, so they potentially conflict
struct S { union { int x; }; struct x {}; };
int main() { return 0; }
