// expect: ill-formed
// [dcl.init.list]/3.7: an empty list for a class without a default constructor
struct S { S(int) {} }; int main() { S s{}; return 0; }
