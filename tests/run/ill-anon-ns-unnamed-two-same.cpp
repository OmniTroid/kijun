// expect: ill-formed
// [basic.scope.scope]/4, /6: members of two anonymous unions of one namespace with one name
namespace { union { int a; }; union { long a; }; }
int main() { return 0; }
