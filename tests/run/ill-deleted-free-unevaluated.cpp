// expect: ill-formed: line 4: the function 'f' is deleted
// [dcl.fct.def.delete]/2 and its note: a construct that designates a deleted function in an unevaluated operand is ill-formed too (S86)
int f(int) = delete;
int main() { return sizeof(f(1)); }
