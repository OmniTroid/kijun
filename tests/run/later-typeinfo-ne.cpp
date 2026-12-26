// expect: not in the reference yet
// [over.match.oper]/3.4: != on std::type_info is rewritten as !(a == b)
#include <typeinfo>
bool f(const std::type_info& a, const std::type_info& b) { return a != b; }
int main() { return 0; }
