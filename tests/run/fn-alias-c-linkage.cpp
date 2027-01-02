// expect: exit 3
// [dcl.link]/5 (S93): a typedef-name of function type declared in a linkage-specification has a function type with C
// language linkage, which a pointer to a C function has
extern "C" { typedef int CF(int); int cg(int x) { return x; } }
CF* p = cg;
int main() { return p(3); }
