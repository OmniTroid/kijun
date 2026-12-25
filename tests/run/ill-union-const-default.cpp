// expect: ill-formed
// [dcl.init.general]/7: a const union without a member with a default member initializer
union U { int a; float f; }; int main() { const U u; return 0; }
