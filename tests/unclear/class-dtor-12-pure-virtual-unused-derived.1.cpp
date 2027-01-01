// [class.dtor]/12, [basic.def.odr]/8, /9 (S89): D's implicitly declared destructor is virtual and not pure, so odr-used and
// implicitly defined, and it calls B's pure virtual destructor, which is then odr-used; no object of D is created
// clang++|g++ -std=c++2c -pedantic-errors -O0|-O2 FILE && ./a.out; echo $?
// Clang 21.1.8 and GCC 16.2.0: linked, exit 0 at -O0 and -O2 (no reference to B::~B is emitted).
// kijun: ill-formed, no diagnostic required (tests/run/ill-odr-dtor-pure-virtual-unused-derived.cpp)
struct B { virtual ~B() = 0; };
struct D : B { };
int main() { return 0; }
