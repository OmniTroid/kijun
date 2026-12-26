// expect: ill-formed
// [basic.scope.scope]/6: a function and then a namespace of one name in one scope potentially conflict
int N() { return 0; }
namespace N { }
int main() { return 0; }
