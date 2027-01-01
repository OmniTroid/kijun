// [basic.def.odr]/8, /9 (S89): the same through a member: D's implicit virtual destructor calls ~S, declared and never defined
// clang++|g++ -std=c++2c -pedantic-errors -O0|-O2 FILE && ./a.out; echo $?
// Clang 21.1.8 and GCC 16.2.0: linked, exit 0 at -O0 and -O2. kijun: ill-formed, the destructor of 'S' is odr-used but not defined
struct S { ~S(); };
struct B { virtual ~B() {} };
struct D : B { S s; };
int main() { return 0; }
