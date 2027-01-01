// expect: ill-formed: line 3: a function that is not a member is explicitly defaulted: only special member functions, comparison operator functions and postfix increment and decrement operator functions are ([dcl.fct.def.default]/1)
// [dcl.fct.def.default]/1: a function that is not a member is not explicitly defaulted (S86)
void f() = default;
int main() {}
