// expect: ill-formed
// [dcl.fct.spec]/2, [class.virtual]/11 (note): a function that is not a member is not virtual
virtual int f();
int main() { return 0; }
