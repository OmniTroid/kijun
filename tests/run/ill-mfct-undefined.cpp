// expect: ill-formed
// [basic.def.odr]/12: an odr-used member function without a definition (no diagnostic required)
struct S { int f(); }; int main() { S s; return s.f(); }
