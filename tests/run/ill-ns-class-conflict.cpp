// expect: ill-formed
// [basic.scope.scope]/6: a namespace and a class of one name in one scope potentially conflict
namespace N { }
struct N { };
int main() { return 0; }
