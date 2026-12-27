// expect: ill-formed
// [dcl.inline]/1: inline on a typedef declaration
inline typedef int I;
int main() { return 0; }
