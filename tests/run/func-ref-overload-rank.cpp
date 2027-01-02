// expect: exit 0
// [over.ics.rank]/3.2.4 (S92): binding an lvalue reference to a function lvalue is better than binding an rvalue reference to
// it (the example of the paragraph); [over.ics.scs]: the function-to-pointer conversion is an Exact Match, so a parameter of
// pointer to function type is chosen over one the pointer converts to by a boolean conversion
void g() {}
int f(void (&)()) { return 1; }
int f(void (&&)()) { return 2; }
int k(void (*)()) { return 3; }
int k(bool) { return 4; }
int main() { return f(g) == 1 && k(g) == 3 && k(&g) == 3 ? 0 : 1; }
