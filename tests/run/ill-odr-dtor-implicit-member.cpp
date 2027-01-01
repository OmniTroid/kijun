// expect: ill-formed
// [class.dtor]/13: the destruction of t invokes T's implicit destructor, odr-used and implicitly defined, which calls ~S,
// odr-used and not defined ([basic.def.odr]/9, /12; S89)
struct S { ~S(); };
struct T { S s; };
int main() { T t; return 0; }
