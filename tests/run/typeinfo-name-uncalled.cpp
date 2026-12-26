// expect: exit 0
// [type.info]: name() is defined in the implementation's <typeinfo>, so a function calling it that is never
// called needs nothing more ([basic.def.odr]/12)
#include <typeinfo>
const char* f(const std::type_info& t) { return t.name(); }
int main() { return 0; }
