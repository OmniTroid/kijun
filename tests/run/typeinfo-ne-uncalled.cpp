// expect: exit 0
// [over.match.oper]/3.4, /10: != on std::type_info is the rewritten candidate !(a == b), better than the
// reversed !(b == a) ([over.match.best.general]/2)
#include <typeinfo>
bool f(const std::type_info& a, const std::type_info& b) { return a != b; }
int main() { return 0; }
