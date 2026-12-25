// expect: ill-formed
// [dcl.init.list]/7.4: a bit-field as wide as its type is narrowed like its type
struct S { unsigned u : 32; } s; int main() { int x{s.u}; return x; }
