// expect: ill-formed
// [dcl.init.general]/7: a const object of a class that is not const-default-constructible
struct S { int x; }; int main() { const S s; return 0; }
