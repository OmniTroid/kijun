// [basic.def.odr]/9, [class.dtor]/14 (S89): sizeof(S{}), a class prvalue not materialized: no destructor potentially invoked
// clang++|g++ -std=c++2c -pedantic-errors -O0|-O2 FILE && ./a.out; echo $?
// Clang 21.1.8 and GCC 16.2.0: linked, exit 0 at -O0 and -O2. kijun: exit 0 (tests/run/odr-dtor-declared-sizeof.cpp)
struct S { ~S(); int v; };
int main() { return sizeof(S{}) == sizeof(int) ? 0 : 1; }
