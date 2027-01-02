// expect: ill-formed: line 3: a function shall not have a return type of type array ([dcl.fct]/16)
// [dcl.fct]/16: `int (h())[2];` declares h a function returning an array type (S92; before, "expected ')'")
int (h())[2];
int main() { return 0; }
