// expect: ill-formed
// [basic.scope.scope]/4, /6: a member alias-declaration and a later enumerator of its name conflict
struct S { using x = int; enum { x }; };
int main() { return 0; }
