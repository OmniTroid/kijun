// expect: ill-formed
// [dcl.fct.def.default]/2: a defaulted copy assignment operator whose parameter is not a reference
struct S { int i; S& operator=(S) = default; }; int main() { S a{1}, b{2}; a = b; return a.i; }
