// expect: ill-formed
// [over.match.oper]/3, /8: no candidate of == is viable for a type_info and an int
#include <typeinfo>
int main() { return typeid(int) == 0; }
