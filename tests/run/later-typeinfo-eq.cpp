// expect: not in the reference yet
// [type.info]/2, [over.match.oper]/3: == on std::type_info calls its operator==
#include <typeinfo>
bool f(const std::type_info& a, const std::type_info& b) { return a == b; }
int main() { return 0; }
