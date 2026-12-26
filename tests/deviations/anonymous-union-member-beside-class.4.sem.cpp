// expect: ill-formed
// [basic.scope.scope]/4, /6: a member enumeration and a member of an anonymous union of its name
struct S { union { int x; }; enum x { a }; };
int main() { return 0; }
