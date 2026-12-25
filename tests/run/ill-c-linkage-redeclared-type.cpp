// expect: ill-formed
// [dcl.link]/7: two declarations of a name with C language linkage declare the same function;
// [basic.link]/11: so they give it the same type.
extern "C" int f(int);
extern "C" int f(long);
int main() { return 0; }
