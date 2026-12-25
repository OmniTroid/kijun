// expect: ill-formed
// [dcl.fct.spec]/2: a block-scope function declaration is not of a member function
int main() { virtual int f(); return 0; }
