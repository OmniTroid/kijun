// expect: ill-formed
// [basic.scope.scope]/4, /6, [class.mem.general]/8: a member typedef-name and a later data member of its
// name conflict
struct S { typedef int x; int x; };
int main() { return 0; }
