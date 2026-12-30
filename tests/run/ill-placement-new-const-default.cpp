// expect: ill-formed
// [dcl.init.general]/7: a new-expression without a new-initializer default-initializes the object it creates, here of
// type const int, which is not a const-default-constructible class type
#include <new>
int main() { int i = 1; new (&i) const int; return 0; }
