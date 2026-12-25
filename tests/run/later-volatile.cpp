// expect: not in the reference yet
// [dcl.type.cv]: a volatile object
int main() { volatile int x = 2; return x; }
