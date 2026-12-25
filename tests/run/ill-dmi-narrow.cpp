// expect: ill-formed
// [dcl.init.list]/7: a narrowing conversion in a braced default member initializer
struct S { char c{300}; }; int main() { S s; return s.c; }
