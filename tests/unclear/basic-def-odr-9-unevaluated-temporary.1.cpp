// [basic.def.odr]/9, [class.dtor]/14, [class.temporary]/1 (S89): the temporary of the unevaluated operand of sizeof is not created;
// is its destructor, declared and never defined, potentially invoked?
// clang++|g++ -std=c++2c -pedantic-errors -O0|-O2 FILE && ./a.out; echo $?
// Clang 21.1.8 and GCC 16.2.0: linked, exit 0 at -O0 and -O2. kijun: exit 0 (not odr-used; tests/run/odr-dtor-declared-sizeof-member.cpp)
struct S { ~S(); int v; };
int main() { return sizeof(S{}.v) == sizeof(int) ? 0 : 1; }
