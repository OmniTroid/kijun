// expect: ill-formed
// [basic.scope.scope]/6: a namespace and a function of one name in one scope potentially conflict
namespace N { }
int N() { return 0; }
int main() { return 0; }
