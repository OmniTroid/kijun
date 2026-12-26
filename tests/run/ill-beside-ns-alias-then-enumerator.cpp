// expect: ill-formed
// [basic.scope.scope]/4, /6: an alias-declaration and a later enumerator of its name conflict
using x = int;
enum { x };
int main() { return 0; }
