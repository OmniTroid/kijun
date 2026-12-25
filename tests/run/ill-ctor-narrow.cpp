// expect: ill-formed
// [dcl.init.list]/3.7: a narrowing conversion of an argument of a constructor in list-initialization
struct S { S(int, int) {} }; int main() { S s{1, 2.5}; return 0; }
