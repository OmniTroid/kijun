// expect: ill-formed
// [dcl.fct.def.default]/2 (example): a defaulted assignment operator with another return type
struct S { int i; void operator=(const S&) = default; }; int main() { S a{1}, b{2}; a = b; return a.i; }
