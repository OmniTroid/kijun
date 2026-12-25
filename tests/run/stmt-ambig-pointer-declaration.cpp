// expect: exit 3
// [stmt.ambig]/1, [dcl.meaning.general]/8: `T(*p) = &a;` declares a pointer `p`
typedef int T;
int main() { int a = 3; int* p = &a; { T(*p) = &a; } return a; }
