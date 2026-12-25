// expect: ill-formed
// [basic.def]/5, [class.mem.general]/11: an inline static data member is a definition, and its class is incomplete there
struct S { int v; inline static S s{}; }; int main() { return 0; }
