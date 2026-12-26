// expect: ill-formed
// [type.info]: the copy constructor of type_info is deleted
#include <typeinfo>
int main() { std::type_info t = typeid(int); return 0; }
