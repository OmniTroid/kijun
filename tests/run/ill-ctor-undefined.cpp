// expect: ill-formed
// [basic.def.odr]/12: an odr-used constructor without a definition (no diagnostic required)
struct S { S(int); }; int main() { S s(1); return 0; }
