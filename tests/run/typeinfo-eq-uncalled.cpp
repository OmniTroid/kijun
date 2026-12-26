// expect: exit 0
// [type.info], [over.match.oper]/3: == on std::type_info calls its member operator==, a member candidate
// better than the synthesized reversed candidate ([over.match.best.general]/2)
#include <typeinfo>
bool f(const std::type_info& a, const std::type_info& b) { return a == b; }
int main() { return 0; }
