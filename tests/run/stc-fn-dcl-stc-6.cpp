// expect: exit 0
// [dcl.stc]/6, its example (the lines on functions that the subset has)
static char* f();
char* f() { return nullptr; }
int main() { return f() == nullptr ? 0 : 1; }
