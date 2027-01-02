// expect: ill-formed: line 3: a function shall not have a return type of type function ([dcl.fct]/16)
// [dcl.fct]/16 (S92): a pointer to a function returning a function
int main() { int (*p)(int)(int); return 0; }
