// expect: ill-formed: line 3: a default argument shall be specified only in the parameter-declaration-clause of a function declaration
// [dcl.fct.default]/3 (S92): a default argument in the declarator of a pointer to function
int (*p)(int = 3);
int main() { return 0; }
