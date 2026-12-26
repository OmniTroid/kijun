// expect: exit 0
// [typeinfo.syn], [exception]: the classes are polymorphic, laid out as the Itanium C++ ABI lays them out
// (DESIGN.md, component 12): a virtual table pointer, and for std::type_info its name
#include <typeinfo>
int main() {
  return sizeof(std::exception) == 8 && sizeof(std::bad_cast) == 8 && sizeof(std::bad_typeid) == 8 &&
         sizeof(std::type_info) == 16 ? 0 : 1;
}
