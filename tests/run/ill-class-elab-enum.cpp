// expect: ill-formed
// [dcl.type.elab]/7: the class-key agrees with an enumeration
enum E { e }; int main() { struct E* p = nullptr; return 0; }
