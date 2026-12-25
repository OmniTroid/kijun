// expect: ill-formed
// [dcl.fct.default]/5: the default argument is checked as the copy-initialization of an int* from 1
int f(int* p = 1);
int main() { return 0; }
