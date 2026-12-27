// expect: exit 3
// [dcl.stc]/6 (note): overloads are distinct entities, each with its own linkage
int f(int) { return 1; }
static int f(long) { return 2; }
int main() { return f(0) + f(0L); }
