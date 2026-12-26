// expect: ill-formed
// [basic.scope.scope]/6: a class and then a namespace of one name in one scope potentially conflict
struct N { };
namespace N { }
int main() { return 0; }
