// expect: ill-formed
// [expr.delete]/1 (S63): an operand of class type is contextually converted to a pointer to object type, by a conversion
// function, which S has none of
struct S { int* p; };
int main() { S s{new int}; delete s; return 0; }
