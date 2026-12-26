// expect: not in the reference yet
// [expr.typeid]: typeid needs the built-in hooks of each type's std::type_info object (MODEL.md 14)
#include <typeinfo>
int main() { return typeid(int).name() != nullptr ? 0 : 1; }
