// expect: exit 0
// [type.info]: before() is defined in the implementation's <typeinfo> ([basic.def.odr]/12)
#include <typeinfo>
bool f(const std::type_info& a, const std::type_info& b) { return a.before(b); }
int main() { return 0; }
