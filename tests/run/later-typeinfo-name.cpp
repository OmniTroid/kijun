// expect: not in the reference yet
// [type.info]/9: name() is the library's, and needs typeid's built-in hooks
#include <typeinfo>
const char* f(const std::type_info& t) { return t.name(); }
int main() { return 0; }
