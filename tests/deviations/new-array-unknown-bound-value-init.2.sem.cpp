// expect: exit 1
// [expr.new]/7 (S65's [I]): an array of no elements of a class type: no constructor or destructor runs
#include <new>
int k = 1;
struct S { S() { k = 5; } ~S() { k = 7; } };
int main() { S* p = new S[](); delete[] p; return k; }
