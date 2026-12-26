// expect: not in the reference yet
// [type.info]/5: before() is the library's, and needs typeid's built-in hooks
#include <typeinfo>
bool f(const std::type_info& a, const std::type_info& b) { return a.before(b); }
int main() { return 0; }
