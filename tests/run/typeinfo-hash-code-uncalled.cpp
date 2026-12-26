// expect: exit 0
// [type.info]: hash_code() is defined in the implementation's <typeinfo> ([basic.def.odr]/12)
#include <typeinfo>
bool f(const std::type_info& a) { return a.hash_code() == 0; }
int main() { return 0; }
