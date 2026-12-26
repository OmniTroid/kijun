// expect: not in the reference yet
// [expr.typeid], [type.info]: the name of the type_info object of an unnamed class is not in the reference yet
#include <typeinfo>
struct { int a; } x;
int main() { return typeid(x) == typeid(x) ? 0 : 1; }
