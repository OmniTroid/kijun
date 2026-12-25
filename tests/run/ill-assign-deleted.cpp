// expect: ill-formed
// [dcl.fct.def.delete]/2: the assignment selects a deleted copy assignment operator
struct S { int v; S& operator=(const S&) = delete; }; int main() { S a{1}, b{2}; a = b; return a.v; }
