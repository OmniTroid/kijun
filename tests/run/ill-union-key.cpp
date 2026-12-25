// expect: ill-formed
// [dcl.type.elab]/7: the class-key agrees in kind: union for a union
union U { int a; }; struct U* p; int main() { return 0; }
