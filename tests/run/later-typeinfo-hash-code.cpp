// expect: not in the reference yet
// [type.info]/7: hash_code() is the library's, and needs typeid's built-in hooks
#include <typeinfo>
bool f(const std::type_info& a) { return a.hash_code() == 0; }
int main() { return 0; }
