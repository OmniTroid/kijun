// expect: ill-formed
// [basic.scope.scope]/6: a namespace and a variable of one name in one scope correspond and denote
// different entities
namespace N { }
int N = 1;
int main() { return 0; }
