// expect: ill-formed
// [basic.scope.scope]/4, /6: an enumerator and a later alias-declaration of its name conflict
enum { x };
using x = int;
int main() { return 0; }
