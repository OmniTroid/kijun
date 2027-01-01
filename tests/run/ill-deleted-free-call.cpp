// expect: ill-formed: line 5: the function 'f' is deleted
// [dcl.fct.def.delete]/2: a call that selects a deleted function that is not a member (S86)
void f(int) = delete;
int f(long) { return 2; }
int main() { return f(1); }
