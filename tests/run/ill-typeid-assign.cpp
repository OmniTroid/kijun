// expect: ill-formed
// [type.info]: the copy assignment operator of type_info is deleted, and the objects are const
#include <typeinfo>
int main() { typeid(int) = typeid(long); return 0; }
