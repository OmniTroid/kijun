// [dcl.init.ref]/5.4 (S90; docs/UNCLEAR.md): an lvalue bit-field bound to an rvalue reference: ill-formed by the letter and by
// CWG3139's suggested resolution ("if the reference is an rvalue reference, the initializer expression shall not be an lvalue").
// clang++ -std=c++2c -pedantic-errors (21.1.8): rejected, "rvalue reference to type 'int' cannot bind to lvalue of type 'int'".
// g++ (16.2.0): rejected, "cannot bind rvalue reference of type 'int&&' to lvalue of type 'signed char:3'".
struct S { int b : 3; };
int main() { S s{2}; int&& r = s.b; return r; }
